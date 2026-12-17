#include "ui/main_window.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QColor>
#include <QCloseEvent>
#include <QFont>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPixmap>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QSplitter>
#include <QStyle>
#include <QTabWidget>
#include <QTextCursor>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>
#include <QWidgetAction>

#include "infra/log_service.h"
#include "ui/code_editor_view.h"
#include "ui/debug_panel.h"
#include "ui/error_banner.h"
#include "ui/find_bar.h"
#include "ui/login_widget.h"
#include "ui/log_panel.h"
#include "ui/output_panel.h"
#include "ui/problem_detail_panel.h"
#include "ui/problems_panel.h"
#include "ui/status_bar.h"
#include "ui/submit_panel.h"
#include "ui/test_panel.h"
#include "ui/theme_palette.h"
#include "ui/theme_style.h"
#include "ui/smooth_widgets.h"
#include "ui/toolbar_icons.h"
#include "ui/toolchain_overlay.h"

namespace {
constexpr int kToolbarAvatarSize = 38;
constexpr int kMenuAvatarSize = 32;
}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
  setWindowTitle(tr("AlgoIDE"));
  resize(1360, 860);
  setMinimumSize(1024, 700);  // 1366x768 / 2560x1440 下均不溢出、不可压缩到不可用
  buildUi();
  buildMenuAndShortcuts();
  updateActionEnablement();
  LOG_INFO("MainWindow created");
}

void MainWindow::buildUi() {
  loginWidget_ = new alg::ui::LoginWidget(this);
  toolchainOverlay_ = new alg::ToolchainOverlay(this);
  problemsPanel_ = new alg::ProblemsPanel(this);
  problemsPanel_->setMinimumWidth(240);  // 侧栏不可压扁
  editor_ = new alg::CodeEditorView(this);
  editor_->setEditable(false);  // 主窗口默认未选题，组合根不必再补一次状态初始化。
  detailPanel_ = new alg::ProblemDetailPanel(this);
  detailPanel_->setMinimumWidth(280);  // 详情不可压扁
  outputPanel_ = new alg::OutputPanel(this);
  testPanel_ = new alg::TestPanel(this);
  submitPanel_ = new alg::SubmitPanel(this);
  logPanel_ = new alg::LogPanel(this);
  debugPanel_ = new alg::DebugPanel(this);

  auto* editorPanel = new QFrame(this);
  editorPanel->setObjectName(QStringLiteral("editorPanel"));
  auto* editorLayout = new QVBoxLayout(editorPanel);
  editorLayout->setContentsMargins(10, 8, 10, 0);
  editorLayout->setSpacing(0);
  // Manual Mode 横幅（TDD 6.4.5）：未匹配到可自动生成的测试驱动时提示，
  // 运行/测试走通用驱动，结果可能不精确。默认隐藏，选题时由组合根控制。
  manualModeBanner_ = new alg::SmoothLabel(tr("手动模式：未匹配到测试驱动，运行/测试走通用驱动，"
                                              "结果可能不精确"), editorPanel);
  manualModeBanner_->setObjectName(QStringLiteral("manualModeBanner"));
  manualModeBanner_->setWordWrap(true);
  refreshManualModeBanner();
  manualModeBanner_->hide();
  editorLayout->addWidget(manualModeBanner_);
  auto* editorTitle = new QLabel(tr("编辑器"), editorPanel);
  editorTitle->setObjectName(QStringLiteral("panelTitle"));
  editorTitle->setProperty("fileTitle", true);
  editorLayout->addWidget(editorTitle);
  editorLayout->addWidget(editor_, 1);
  // 查找/替换条：嵌入编辑器面板底部（默认隐藏，Ctrl+F / Ctrl+H 打开）
  findBar_ = new alg::FindBar(editorPanel);
  editor_->setFindBar(findBar_);
  editorLayout->addWidget(findBar_);

  connect(editor_, &alg::CodeEditorView::filePathChanged, this, [editorTitle](const QString&) {
    // 文件名与未保存圆点由编辑器自带 editorHeader 展示（审计 D：脏标记），
    // 此处保持固定小节标题，避免与编辑器文件名条重复。
    editorTitle->setText(MainWindow::tr("编辑器"));
  });
  // 编辑器内 Ctrl+Enter → 提交（PRD 20.2 / 审计 D9 显式处理）
  connect(editor_, &alg::CodeEditorView::submitRequested, this,
          [this]() { emit submitRequested(submitPanel_->autoTestEnabled()); });

  topSplitter_ = new QSplitter(Qt::Horizontal, this);
  topSplitter_->setObjectName(QStringLiteral("topSplitter"));
  topSplitter_->addWidget(problemsPanel_);
  topSplitter_->addWidget(editorPanel);
  topSplitter_->addWidget(detailPanel_);
  topSplitter_->setStretchFactor(0, 0);
  topSplitter_->setStretchFactor(1, 1);
  topSplitter_->setStretchFactor(2, 0);
  topSplitter_->setSizes({280, 620, 360});
  topSplitter_->setHandleWidth(1);
  for (int i = 0; i < topSplitter_->count(); ++i) {
    topSplitter_->setCollapsible(i, false);
    topSplitter_->handle(i)->installEventFilter(this);
  }

  bottomTabs_ = new QTabWidget(this);
  bottomTabs_->setObjectName(QStringLiteral("bottomTabs"));
  bottomTabs_->addTab(outputPanel_, tr("输出"));
  bottomTabs_->addTab(testPanel_, tr("测试"));
  bottomTabs_->addTab(submitPanel_, tr("提交"));
  bottomTabs_->addTab(logPanel_, tr("日志"));
  bottomTabs_->addTab(debugPanel_, tr("调试"));
  // 用户点击 Tab：主动聚焦底栏；程序 activateBottomTab(KeepEditor) 时抑制
  connect(bottomTabs_, &QTabWidget::currentChanged, this, [this](int) {
    if (suppressBottomFocusOnTabChange_) return;
    focusCurrentBottomPanel();
  });

  verticalSplitter_ = new QSplitter(Qt::Vertical, this);
  verticalSplitter_->setObjectName(QStringLiteral("verticalSplitter"));
  verticalSplitter_->addWidget(topSplitter_);
  verticalSplitter_->addWidget(bottomTabs_);
  verticalSplitter_->setStretchFactor(0, 3);
  verticalSplitter_->setStretchFactor(1, 1);
  verticalSplitter_->setSizes({560, 260});
  verticalSplitter_->setHandleWidth(1);
  // 顶栏不可塌到 0；底栏可压得很矮（甚至收起），避免被子控件 minimumHeight 顶死。
  topSplitter_->setMinimumHeight(160);
  bottomTabs_->setMinimumHeight(72);
  verticalSplitter_->setCollapsible(0, false);
  verticalSplitter_->setCollapsible(1, true);
  verticalSplitter_->handle(0)->installEventFilter(this);

  auto* central = new QWidget(this);
  auto* centralLayout = new QVBoxLayout(central);
  centralLayout->setContentsMargins(0, 0, 0, 0);
  centralLayout->setSpacing(0);
  centralLayout->addWidget(verticalSplitter_, 1);
  setCentralWidget(central);

  // 顶部居中气泡：叠在 central 上，不占布局高度
  errorBanner_ = new alg::ErrorBanner(central);
  errorBanner_->raise();

  // 工具栏：Run / Test / Submit / Debug（图标 + 文字 + 悬停提示）
  auto* toolbar = addToolBar(tr("运行"));
  toolbar->setMovable(false);
  toolbar->setObjectName(QStringLiteral("mainToolBar"));
  toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  toolbar->setIconSize(QSize(18, 18));
  const auto addToolbarAction = [toolbar](const QString& text, const QString& objectName) {
    auto* action = new QAction(text, toolbar);
    auto* button = new alg::SmoothToolButton(toolbar);
    button->setObjectName(objectName);
    button->setDefaultAction(action);
    toolbar->addWidget(button);
    return action;
  };
  runAction_ = addToolbarAction(tr("运行"), QStringLiteral("primaryToolButton"));
  testAction_ = addToolbarAction(tr("测试"), QStringLiteral("testToolButton"));
  submitAction_ = addToolbarAction(tr("提交"), QStringLiteral("submitToolButton"));
  debugAction_ = addToolbarAction(tr("调试"), QStringLiteral("debugToolButton"));
  refreshToolbarIcons();
  runAction_->setToolTip(tr("运行（F6）\n编译并用当前模式运行代码"));
  testAction_->setToolTip(tr("测试（F7）\n运行全部本地测试用例"));
  submitAction_->setToolTip(tr("提交（Ctrl+Enter）\n提交到 OJ 判题"));
  debugAction_->setToolTip(tr("调试（F5）\n开始调试 / 继续执行"));
  connect(runAction_, &QAction::triggered, this,
          [this]() { emit runRequested(outputPanel_->customInput()); });
  connect(testAction_, &QAction::triggered, this, [this]() { emit testRequested(); });
  connect(submitAction_, &QAction::triggered, this,
          [this]() { emit submitRequested(submitPanel_->autoTestEnabled()); });
  connect(debugAction_, &QAction::triggered, this, [this]() { emit debugRequested(); });
  // 工具链遮罩「打开诊断日志」（审计 M18b）→ 与视图菜单同入口
  connect(toolchainOverlay_, &alg::ToolchainOverlay::openDiagnosticsRequested, this,
          [this]() { emit openLogsRequested(); });

  // 弹性占位：必须透明，否则 Windows 默认给 QWidget 铺一层系统灰底。
  auto* spacer = new QWidget(toolbar);
  spacer->setObjectName(QStringLiteral("toolBarSpacer"));
  spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  spacer->setAttribute(Qt::WA_StyledBackground, true);
  spacer->setAutoFillBackground(false);
  toolbar->addWidget(spacer);

  accountChip_ = new QWidget(toolbar);
  accountChip_->setObjectName(QStringLiteral("accountToolButton"));
  accountChip_->setFixedSize(kToolbarAvatarSize, kToolbarAvatarSize);
  accountChip_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
  accountChip_->setCursor(Qt::PointingHandCursor);
  accountChip_->setToolTip(tr("账号"));
  accountChip_->setAttribute(Qt::WA_StyledBackground, true);
  auto* chipLayout = new QHBoxLayout(accountChip_);
  chipLayout->setContentsMargins(0, 0, 0, 0);
  chipLayout->setSpacing(0);
  accountToolbarAvatar_ = new QLabel(accountChip_);
  accountToolbarAvatar_->setObjectName(QStringLiteral("accountToolbarAvatar"));
  accountToolbarAvatar_->setFixedSize(kToolbarAvatarSize, kToolbarAvatarSize);
  accountToolbarAvatar_->setScaledContents(true);
  accountToolbarAvatar_->setAlignment(Qt::AlignCenter);
  chipLayout->addWidget(accountToolbarAvatar_);
  accountChip_->installEventFilter(this);
  avatarNam_ = new QNetworkAccessManager(this);

  accountMenu_ = new alg::SmoothMenu(accountChip_);
  accountMenu_->setObjectName(QStringLiteral("accountMenu"));
  auto* header = new QWidget(accountMenu_);
  header->setObjectName(QStringLiteral("accountMenuHeader"));
  auto* headerLayout = new QHBoxLayout(header);
  headerLayout->setContentsMargins(10, 8, 12, 8);
  headerLayout->setSpacing(10);
  accountMenuAvatarLabel_ = new QLabel(header);
  accountMenuAvatarLabel_->setFixedSize(kMenuAvatarSize, kMenuAvatarSize);
  accountMenuAvatarLabel_->setScaledContents(true);
  auto* nameCol = new QVBoxLayout;
  nameCol->setContentsMargins(0, 0, 0, 0);
  nameCol->setSpacing(2);
  accountMenuNameLabel_ = new QLabel(tr("未登录"), header);
  accountMenuNameLabel_->setObjectName(QStringLiteral("accountMenuName"));
  accountMenuHintLabel_ = new QLabel(tr("点击登录 LeetCode"), header);
  accountMenuHintLabel_->setObjectName(QStringLiteral("accountMenuHint"));
  nameCol->addWidget(accountMenuNameLabel_);
  nameCol->addWidget(accountMenuHintLabel_);
  headerLayout->addWidget(accountMenuAvatarLabel_);
  headerLayout->addLayout(nameCol, 1);
  auto* headerAction = new QWidgetAction(accountMenu_);
  headerAction->setDefaultWidget(header);
  accountMenu_->addAction(headerAction);
  accountMenu_->addSeparator();
  profileAction_ = accountMenu_->addAction(tr("个人信息"));
  profileAction_->setEnabled(false);
  retryNetworkAction_ = accountMenu_->addAction(tr("立即重试"));
  retryNetworkAction_->setVisible(false);
  accountMenu_->addSeparator();
  loginAction_ = accountMenu_->addAction(tr("登录…"));
  logoutAction_ = accountMenu_->addAction(tr("退出登录"));
  logoutAction_->setEnabled(false);
  toolbar->addWidget(accountChip_);
  refreshAccountChip();
  connect(loginAction_, &QAction::triggered, this, [this]() { emit loginRequested(); });
  connect(logoutAction_, &QAction::triggered, this, [this]() { emit logoutRequested(); });
  connect(profileAction_, &QAction::triggered, this, [this]() { emit profileRequested(); });
  connect(retryNetworkAction_, &QAction::triggered, this, [this]() { emit networkRetryRequested(); });

  statusBar_ = new alg::StatusBar(this);
  setStatusBar(statusBar_);

  // 状态栏：编辑器光标行列（PRD 20.1）
  connect(editor_, &alg::CodeEditorView::cursorPositionChanged, this, [this]() {
    const QTextCursor cursor = editor_->textCursor();
    statusBar_->setCursorPosition(cursor.blockNumber() + 1, cursor.columnNumber() + 1);
  });
}

void MainWindow::buildMenuAndShortcuts() {
  // 快捷键与 PRD 20.2 / TDD 7.3 对齐
  runAction_->setShortcut(QKeySequence(Qt::Key_F6));           // 编译并运行
  testAction_->setShortcut(QKeySequence(Qt::Key_F7));          // 本地测试
  debugAction_->setShortcut(QKeySequence(Qt::Key_F5));         // 开始调试 / 继续
  submitAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Enter")));  // 提交

  const auto addMenu = [this](const QString& title) {
    auto* menu = new alg::SmoothMenu(menuBar());
    // addMenu(QMenu*) 使用 menuAction 的现有文本，不会自动采用 addMenu(title)。
    // 漏设标题会产生空菜单项，Windows 下整个菜单栏高度因此退化为 0。
    menu->setTitle(title);
    menuBar()->addMenu(menu);
    return menu;
  };
  auto* editMenu = addMenu(tr("编辑(&E)"));
  undoAction_ = editMenu->addAction(tr("撤销"));
  undoAction_->setShortcut(QKeySequence::Undo);
  undoAction_->setEnabled(false);
  connect(undoAction_, &QAction::triggered, editor_, &QPlainTextEdit::undo);
  redoAction_ = editMenu->addAction(tr("重做"));
  redoAction_->setShortcut(QKeySequence::Redo);
  redoAction_->setEnabled(false);
  connect(redoAction_, &QAction::triggered, editor_, &QPlainTextEdit::redo);
  connect(editor_, &QPlainTextEdit::undoAvailable, this, [this](bool available) {
    if (undoAction_) undoAction_->setEnabled(available && hasProblem_);
  });
  connect(editor_, &QPlainTextEdit::redoAvailable, this, [this](bool available) {
    if (redoAction_) redoAction_->setEnabled(available && hasProblem_);
  });
  editMenu->addSeparator();
  saveAction_ = editMenu->addAction(tr("保存"));
  saveAction_->setShortcut(QKeySequence::Save);  // Ctrl+S
  connect(saveAction_, &QAction::triggered, editor_, &alg::CodeEditorView::save);
  findAction_ = editMenu->addAction(tr("查找…"));
  findAction_->setShortcut(QKeySequence::Find);  // Ctrl+F
  connect(findAction_, &QAction::triggered, this,
          [this]() { findBar_->open(false); });
  replaceAction_ = editMenu->addAction(tr("替换…"));
  replaceAction_->setShortcut(QKeySequence::Replace);  // Ctrl+H
  connect(replaceAction_, &QAction::triggered, this,
          [this]() { findBar_->open(true); });

  auto* runMenu = addMenu(tr("运行(&R)"));
  runMenu->addAction(runAction_);
  runMenu->addAction(testAction_);
  runMenu->addAction(debugAction_);
  compileAction_ = runMenu->addAction(tr("编译(&C)"));
  compileAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+B")));
  connect(compileAction_, &QAction::triggered, this, [this]() { emit compileRequested(); });
  debugStopAction_ = runMenu->addAction(tr("停止调试"));
  debugStopAction_->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F5));
  connect(debugStopAction_, &QAction::triggered, debugPanel_, &alg::DebugPanel::stopRequested);
  stepOverAction_ = runMenu->addAction(tr("单步"));
  stepOverAction_->setShortcut(QKeySequence(Qt::Key_F10));
  connect(stepOverAction_, &QAction::triggered, debugPanel_, &alg::DebugPanel::stepOverRequested);
  stepIntoAction_ = runMenu->addAction(tr("步入"));
  stepIntoAction_->setShortcut(QKeySequence(Qt::Key_F11));
  connect(stepIntoAction_, &QAction::triggered, debugPanel_, &alg::DebugPanel::stepIntoRequested);
  stepOutAction_ = runMenu->addAction(tr("步出"));
  stepOutAction_->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F11));
  connect(stepOutAction_, &QAction::triggered, debugPanel_, &alg::DebugPanel::stepOutRequested);
  runMenu->addSeparator();
  runMenu->addAction(submitAction_);

  // Ctrl+Tab / Ctrl+Shift+Tab 循环切换底部面板（ApplicationShortcut：
  // 焦点在任意控件时均生效，覆盖 PRD 20.2 "切换底部面板"）
  auto* nextTabAction = new QAction(this);
  nextTabAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Tab")));
  nextTabAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(nextTabAction);
  connect(nextTabAction, &QAction::triggered, this, [this]() { cycleBottomTab(1); });
  auto* prevTabAction = new QAction(this);
  prevTabAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+Tab")));
  prevTabAction->setShortcutContext(Qt::ApplicationShortcut);
  addAction(prevTabAction);
  connect(prevTabAction, &QAction::triggered, this, [this]() { cycleBottomTab(-1); });

  // Esc：焦点在底栏内时回编辑器（交互规格 P0，对标 CLion）
  auto* escapeBottom = new QShortcut(QKeySequence(Qt::Key_Escape), this);
  escapeBottom->setContext(Qt::ApplicationShortcut);
  connect(escapeBottom, &QShortcut::activated, this, [this]() {
    if (!isFocusInBottomPanel()) return;
    focusEditor();
  });

  // 视图：主题切换（纯 UI）
  auto* viewMenu = addMenu(tr("视图(&V)"));
  auto* themeGroup = new QActionGroup(this);
  themeGroup->setExclusive(true);
  auto* darkAction = viewMenu->addAction(tr("深色主题"));
  auto* lightAction = viewMenu->addAction(tr("浅色主题"));
  darkThemeAction_ = darkAction;
  lightThemeAction_ = lightAction;
  darkAction->setCheckable(true);
  lightAction->setCheckable(true);
  themeGroup->addAction(darkAction);
  themeGroup->addAction(lightAction);
  syncThemeMenu();  // 跟随启动时已应用的持久化主题，勿写死深色
  const auto applyTheme = [this](alg::theme::Mode mode) {
    if (auto* app = qobject_cast<QApplication*>(QCoreApplication::instance())) {
      alg::theme::applyApplicationTheme(*app, mode);
      onThemeApplied();
    }
  };
  connect(darkAction, &QAction::triggered, this, [applyTheme, this]() {
    applyTheme(alg::theme::Mode::Dark);
    emit themeChanged(static_cast<int>(alg::theme::Mode::Dark));
  });
  connect(lightAction, &QAction::triggered, this, [applyTheme, this]() {
    applyTheme(alg::theme::Mode::Light);
    emit themeChanged(static_cast<int>(alg::theme::Mode::Light));
  });

  // 面板显隐：可折叠工作区，底部面板被程序激活时会自动恢复。
  viewMenu->addSeparator();
  toggleProblemsPanelAction_ = viewMenu->addAction(tr("题目侧栏"));
  toggleProblemsPanelAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+Left")));
  toggleDetailPanelAction_ = viewMenu->addAction(tr("题目详情"));
  toggleDetailPanelAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+Right")));
  toggleBottomPanelAction_ = viewMenu->addAction(tr("底部面板"));
  toggleBottomPanelAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+Down")));
  const auto bindPanelAction = [this](QAction* action, Panel panel) {
    action->setCheckable(true);
    action->setChecked(isPanelVisible(panel));
    connect(action, &QAction::toggled, this,
            [this, panel](bool visible) { setPanelVisible(panel, visible); });
  };
  bindPanelAction(toggleProblemsPanelAction_, Panel::Problems);
  bindPanelAction(toggleDetailPanelAction_, Panel::Detail);
  bindPanelAction(toggleBottomPanelAction_, Panel::Bottom);

  // 稳定的对象名用于 UI 自动化和回归测试，不依赖中文标题。
  const QList<QPair<QAction*, QString>> actionNames = {
      {runAction_, QStringLiteral("runAction")},
      {testAction_, QStringLiteral("testAction")},
      {compileAction_, QStringLiteral("compileAction")},
      {submitAction_, QStringLiteral("submitAction")},
      {debugAction_, QStringLiteral("debugAction")},
      {debugStopAction_, QStringLiteral("debugStopAction")},
      {stepOverAction_, QStringLiteral("stepOverAction")},
      {stepIntoAction_, QStringLiteral("stepIntoAction")},
      {stepOutAction_, QStringLiteral("stepOutAction")},
      {undoAction_, QStringLiteral("undoAction")},
      {redoAction_, QStringLiteral("redoAction")},
      {saveAction_, QStringLiteral("saveAction")},
      {findAction_, QStringLiteral("findAction")},
      {replaceAction_, QStringLiteral("replaceAction")},
      {darkThemeAction_, QStringLiteral("darkThemeAction")},
      {lightThemeAction_, QStringLiteral("lightThemeAction")},
      {toggleProblemsPanelAction_, QStringLiteral("toggleProblemsPanelAction")},
      {toggleDetailPanelAction_, QStringLiteral("toggleDetailPanelAction")},
      {toggleBottomPanelAction_, QStringLiteral("toggleBottomPanelAction")}};
  for (const auto& named : actionNames) named.first->setObjectName(named.second);

  connect(topSplitter_, &QSplitter::splitterMoved, this, &MainWindow::layoutChanged);
  connect(verticalSplitter_, &QSplitter::splitterMoved, this, &MainWindow::layoutChanged);

  // 视图：主题 / 打开日志目录
  viewMenu->addSeparator();
  auto* openLogsAction = viewMenu->addAction(tr("打开日志目录"));
  connect(openLogsAction, &QAction::triggered, this, [this]() { emit openLogsRequested(); });

  auto* toolsMenu = addMenu(tr("工具(&T)"));
  openWorkspaceAction_ = toolsMenu->addAction(tr("打开工作区目录"));
  connect(openWorkspaceAction_, &QAction::triggered, this, &MainWindow::openWorkspaceRequested);
  toolsMenu->addSeparator();
  auto* settingsAction = toolsMenu->addAction(tr("设置…"));
  settingsAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+,")));
  connect(settingsAction, &QAction::triggered, this, [this]() { emit settingsRequested(); });

  auto* helpMenu = addMenu(tr("帮助(&H)"));
  auto* aboutAction = helpMenu->addAction(tr("关于 AlgoIDE"));
  connect(aboutAction, &QAction::triggered, this, &MainWindow::aboutRequested);

  // 弹出前只刷菜单，避免 Windows 原生样式盖掉文字色
  for (QMenu* menu : findChildren<QMenu*>()) {
    connect(menu, &QMenu::aboutToShow, this, []() {
      if (auto* app = qobject_cast<QApplication*>(QCoreApplication::instance()))
        alg::theme::refreshMenus(*app);
    });
  }
}

void MainWindow::onThemeApplied() {
  syncThemeMenu();
  refreshThemedWidgets();
}

void MainWindow::syncThemeMenu() {
  const bool dark = alg::theme::isDark();
  if (darkThemeAction_) darkThemeAction_->setChecked(dark);
  if (lightThemeAction_) lightThemeAction_->setChecked(!dark);
}

void MainWindow::refreshThemedWidgets() {
  refreshToolbarIcons();
  refreshManualModeBanner();
  if (problemsPanel_) problemsPanel_->refreshTheme();
  if (detailPanel_) detailPanel_->refreshTheme();
  if (errorBanner_) errorBanner_->refreshTheme();
  if (loginWidget_) loginWidget_->refreshTheme();
  QTimer::singleShot(0, this, [this]() {
    if (editor_) editor_->refreshTheme();
    if (statusBar_) statusBar_->refreshTheme();
    if (toolchainOverlay_) toolchainOverlay_->refreshTheme();
    if (outputPanel_) outputPanel_->refreshTheme();
    if (testPanel_) testPanel_->refreshTheme();
    if (submitPanel_) submitPanel_->refreshTheme();
    if (logPanel_) logPanel_->refreshTheme();
    if (debugPanel_) debugPanel_->refreshTheme();
  });
}

void MainWindow::refreshManualModeBanner() {
  if (!manualModeBanner_) return;
  static_cast<alg::SmoothLabel*>(manualModeBanner_)
      ->setSurface(alg::theme::isDark() ? QColor(0x2A, 0x25, 0x14) : QColor(0xFF, 0xF8, 0xE6),
                   alg::theme::bg3(), 5);
  manualModeBanner_->setStyleSheet(QStringLiteral(
      "QLabel#manualModeBanner { color: %1; background: transparent; border: none;"
      "padding: 6px 10px; }")
          .arg(alg::theme::medium().name()));
}

void MainWindow::refreshToolbarIcons() {
  const QColor ink = alg::theme::text0();
  if (runAction_) runAction_->setIcon(alg::toolbar_icons::play(ink));
  if (testAction_) testAction_->setIcon(alg::toolbar_icons::flask(ink));
  if (submitAction_) submitAction_->setIcon(alg::toolbar_icons::upload(ink));
  if (debugAction_) debugAction_->setIcon(alg::toolbar_icons::bug(ink));
}

QString MainWindow::layoutState() const {
  QJsonObject root;
  root.insert(QStringLiteral("version"), 1);
  root.insert(QStringLiteral("geometry"), QString::fromLatin1(saveGeometry().toBase64()));
  root.insert(QStringLiteral("topSplitter"),
              QString::fromLatin1(topSplitter_->saveState().toBase64()));
  root.insert(QStringLiteral("verticalSplitter"),
              QString::fromLatin1(verticalSplitter_->saveState().toBase64()));
  root.insert(QStringLiteral("showProblems"), isPanelVisible(Panel::Problems));
  root.insert(QStringLiteral("showDetail"), isPanelVisible(Panel::Detail));
  root.insert(QStringLiteral("showBottom"), isPanelVisible(Panel::Bottom));
  return QString::fromLatin1(QJsonDocument(root).toJson(QJsonDocument::Compact).toBase64());
}

bool MainWindow::restoreLayoutState(const QString& state) {
  if (state.isEmpty() || !topSplitter_ || !verticalSplitter_) return false;
  QJsonParseError error{};
  const QJsonDocument document =
      QJsonDocument::fromJson(QByteArray::fromBase64(state.toLatin1()), &error);
  if (error.error != QJsonParseError::NoError || !document.isObject()) return false;
  const QJsonObject root = document.object();
  if (root.value(QStringLiteral("version")).toInt(-1) != 1) return false;
  const QStringList binaryKeys = {QStringLiteral("geometry"), QStringLiteral("topSplitter"),
                                  QStringLiteral("verticalSplitter")};
  for (const QString& key : binaryKeys)
    if (!root.value(key).isString() || root.value(key).toString().isEmpty()) return false;
  const QStringList visibilityKeys = {QStringLiteral("showProblems"),
                                      QStringLiteral("showDetail"),
                                      QStringLiteral("showBottom")};
  for (const QString& key : visibilityKeys)
    if (!root.value(key).isBool()) return false;

  // Qt 6 的严格 Base64 解码会拒绝截断或含非法字符的持久化内容。
  const QByteArray geometry = QByteArray::fromBase64(
      root.value(QStringLiteral("geometry")).toString().toLatin1(),
      QByteArray::AbortOnBase64DecodingErrors);
  const QByteArray top = QByteArray::fromBase64(
      root.value(QStringLiteral("topSplitter")).toString().toLatin1(),
      QByteArray::AbortOnBase64DecodingErrors);
  const QByteArray vertical = QByteArray::fromBase64(
      root.value(QStringLiteral("verticalSplitter")).toString().toLatin1(),
      QByteArray::AbortOnBase64DecodingErrors);
  if (geometry.isEmpty() || top.isEmpty() || vertical.isEmpty()) return false;

  restoringLayout_ = true;
  setPanelVisible(Panel::Problems, root.value(QStringLiteral("showProblems")).toBool());
  setPanelVisible(Panel::Detail, root.value(QStringLiteral("showDetail")).toBool());
  setPanelVisible(Panel::Bottom, root.value(QStringLiteral("showBottom")).toBool());
  const bool restored = restoreGeometry(geometry) && topSplitter_->restoreState(top) &&
                        verticalSplitter_->restoreState(vertical);
  restoringLayout_ = false;
  return restored;
}

void MainWindow::setPanelVisible(Panel panel, bool visible) {
  QWidget* widget = nullptr;
  QAction* action = nullptr;
  switch (panel) {
    case Panel::Problems:
      widget = problemsPanel_;
      action = toggleProblemsPanelAction_;
      break;
    case Panel::Detail:
      widget = detailPanel_;
      action = toggleDetailPanelAction_;
      break;
    case Panel::Bottom:
      widget = bottomTabs_;
      action = toggleBottomPanelAction_;
      break;
  }
  if (!widget || widget->isHidden() == !visible) {
    if (action) {
      const QSignalBlocker blocker(action);
      action->setChecked(visible);
    }
    return;
  }
  widget->setVisible(visible);
  if (action) {
    const QSignalBlocker blocker(action);
    action->setChecked(visible);
  }
  if (!restoringLayout_) emit layoutChanged();
}

bool MainWindow::isPanelVisible(Panel panel) const {
  const QWidget* widget = nullptr;
  switch (panel) {
    case Panel::Problems: widget = problemsPanel_; break;
    case Panel::Detail: widget = detailPanel_; break;
    case Panel::Bottom: widget = bottomTabs_; break;
  }
  // isVisible() 在顶层窗口尚未 show 时恒为 false，不能用于恢复布局。
  return widget && !widget->isHidden();
}

void MainWindow::closeEvent(QCloseEvent* event) {
  emit layoutSaveRequested();
  QMainWindow::closeEvent(event);
}

void MainWindow::resizeEvent(QResizeEvent* event) {
  QMainWindow::resizeEvent(event);
  if (!restoringLayout_) emit layoutChanged();
}

void MainWindow::moveEvent(QMoveEvent* event) {
  QMainWindow::moveEvent(event);
  if (!restoringLayout_) emit layoutChanged();
}

void MainWindow::activateBottomTab(BottomTab tab, FocusPolicy policy) {
  if (!bottomTabs_) return;
  const int index = static_cast<int>(tab);
  if (index < 0 || index >= bottomTabs_->count()) return;
  setPanelVisible(Panel::Bottom, true);
  suppressBottomFocusOnTabChange_ = true;
  bottomTabs_->setCurrentIndex(index);
  suppressBottomFocusOnTabChange_ = false;
  if (policy == FocusPolicy::FocusPanel) focusCurrentBottomPanel();
}

void MainWindow::focusEditor() {
  if (editor_) editor_->setFocus(Qt::OtherFocusReason);
}

void MainWindow::focusCurrentBottomPanel() {
  if (!bottomTabs_) return;
  if (QWidget* page = bottomTabs_->currentWidget()) page->setFocus(Qt::TabFocusReason);
}

bool MainWindow::isFocusInBottomPanel() const {
  if (!bottomTabs_) return false;
  QWidget* f = QApplication::focusWidget();
  if (!f) return false;
  return f == bottomTabs_ || bottomTabs_->isAncestorOf(f);
}

void MainWindow::cycleBottomTab(int delta) {
  if (!bottomTabs_) return;
  const int count = bottomTabs_->count();
  if (count < 2) return;
  const int next = (bottomTabs_->currentIndex() + delta + count) % count;
  activateBottomTab(static_cast<BottomTab>(next), FocusPolicy::FocusPanel);
}

// 双击 splitter 手柄 → 复位到初始比例（交互细节：可复位到合理比例）
bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() == QEvent::MouseButtonRelease) {
    auto* mouseEvent = static_cast<QMouseEvent*>(event);
    if (mouseEvent->button() == Qt::LeftButton && watched == accountChip_ && accountMenu_) {
      accountMenu_->popup(accountChip_->mapToGlobal(QPoint(0, accountChip_->height())));
      return true;
    }
  }
  if (event->type() == QEvent::MouseButtonDblClick) {
    auto* mouseEvent = static_cast<QMouseEvent*>(event);
    if (mouseEvent->button() == Qt::LeftButton) {
      if (watched == topSplitter_->handle(0) || watched == topSplitter_->handle(1)) {
        topSplitter_->setSizes({280, 620, 360});
        return true;
      }
      if (watched == verticalSplitter_->handle(0)) {
        verticalSplitter_->setSizes({560, 260});
        return true;
      }
    }
  }
  return QMainWindow::eventFilter(watched, event);
}

alg::ProblemsPanel* MainWindow::problemsPanel() const {
  return problemsPanel_;
}

alg::ProblemDetailPanel* MainWindow::detailPanel() const {
  return detailPanel_;
}

alg::CodeEditorView* MainWindow::editor() const {
  return editor_;
}

alg::OutputPanel* MainWindow::outputPanel() const {
  return outputPanel_;
}

alg::TestPanel* MainWindow::testPanel() const {
  return testPanel_;
}

alg::SubmitPanel* MainWindow::submitPanel() const {
  return submitPanel_;
}

alg::ui::LoginWidget* MainWindow::loginWidget() const {
  return loginWidget_;
}

alg::ErrorBanner* MainWindow::errorBanner() const {
  return errorBanner_;
}

alg::ToolchainOverlay* MainWindow::toolchainOverlay() const {
  return toolchainOverlay_;
}

alg::LogPanel* MainWindow::logPanel() const {
  return logPanel_;
}

alg::DebugPanel* MainWindow::debugPanel() const {
  return debugPanel_;
}

void MainWindow::setDebugAvailable(bool available) {
  debugAvailable_ = available;
  updateActionEnablement();
}

void MainWindow::setDebugState(alg::DebugState state) {
  debugState_ = state;
  updateActionEnablement();
}

void MainWindow::setProblemSelected(bool selected) {
  hasProblem_ = selected;
  if (editor_) editor_->setEditable(selected);
  updateActionEnablement();
}

void MainWindow::updateActionEnablement() {
  const bool canOperate = hasProblem_ && !busy_;
  const bool canSubmit = hasProblem_ && loggedIn_ && !busy_;
  const bool canEdit = hasProblem_;
  if (runAction_) runAction_->setEnabled(canOperate);
  if (testAction_) testAction_->setEnabled(canOperate);
  if (compileAction_) compileAction_->setEnabled(canOperate);
  if (submitAction_) submitAction_->setEnabled(canSubmit);
  if (openWorkspaceAction_) openWorkspaceAction_->setEnabled(hasProblem_);
  if (saveAction_) saveAction_->setEnabled(canEdit);
  if (findAction_) findAction_->setEnabled(canEdit);
  if (replaceAction_) replaceAction_->setEnabled(canEdit);
  if (undoAction_)
    undoAction_->setEnabled(canEdit && editor_ && editor_->document()->isUndoAvailable());
  if (redoAction_)
    redoAction_->setEnabled(canEdit && editor_ && editor_->document()->isRedoAvailable());

  const bool gdb = debugAvailable_;
  const bool starting = debugState_ == alg::DebugState::Starting;
  const bool running = debugState_ == alg::DebugState::Running;
  const bool stopped = debugState_ == alg::DebugState::Stopped;
  const bool sessionActive = starting || running || stopped;

  if (!gdb) {
    if (debugAction_) debugAction_->setEnabled(false);
    if (debugStopAction_) debugStopAction_->setEnabled(false);
    if (stepOverAction_) stepOverAction_->setEnabled(false);
    if (stepIntoAction_) stepIntoAction_->setEnabled(false);
    if (stepOutAction_) stepOutAction_->setEnabled(false);
    return;
  }

  if (debugStopAction_) debugStopAction_->setEnabled(sessionActive);
  if (stepOverAction_) stepOverAction_->setEnabled(stopped);
  if (stepIntoAction_) stepIntoAction_->setEnabled(stopped);
  if (stepOutAction_) stepOutAction_->setEnabled(stopped);

  if (debugAction_) {
    if (starting || running)
      debugAction_->setEnabled(false);
    else if (stopped)
      debugAction_->setEnabled(true);  // 继续（F5 → debugRequested → cont）
    else
      debugAction_->setEnabled(canOperate);  // Idle：选题且非忙
  }
}

void MainWindow::setSessionStatus(const QString& username, const QString& avatarUrl,
                                  const QString& userSlug) {
  accountOffline_ = false;
  accountUserSlug_ = userSlug;
  loggedIn_ = !username.isEmpty();
  statusBar_->setSessionStatus(username);
  loginAction_->setEnabled(username.isEmpty());
  logoutAction_->setEnabled(!username.isEmpty());
  if (profileAction_) profileAction_->setEnabled(!username.isEmpty());
  if (accountMenuNameLabel_)
    accountMenuNameLabel_->setText(username.isEmpty() ? tr("未登录") : username);
  if (accountMenuHintLabel_) {
    accountMenuHintLabel_->setText(username.isEmpty() ? tr("点击登录 LeetCode")
                                                      : (userSlug.isEmpty() ? QString() : userSlug));
    accountMenuHintLabel_->setVisible(username.isEmpty() || !userSlug.isEmpty());
  }
  if (accountChip_)
    accountChip_->setToolTip(username.isEmpty() ? tr("账号") : username);
  loadAccountAvatar(avatarUrl);
  updateActionEnablement();
}

void MainWindow::setSessionOffline(const QString& username, const QString& avatarUrl,
                                   const QString& userSlug) {
  accountOffline_ = true;
  accountUserSlug_ = userSlug;
  loggedIn_ = !username.isEmpty();
  statusBar_->setSessionStatus(username);
  loginAction_->setEnabled(true);
  logoutAction_->setEnabled(true);
  if (profileAction_) profileAction_->setEnabled(!userSlug.isEmpty());
  if (accountMenuNameLabel_)
    accountMenuNameLabel_->setText(username.isEmpty() ? tr("离线") : tr("%1（离线）").arg(username));
  if (accountMenuHintLabel_) {
    accountMenuHintLabel_->setText(tr("网络不可用，已保留本地会话"));
    accountMenuHintLabel_->setVisible(true);
  }
  if (accountChip_)
    accountChip_->setToolTip(username.isEmpty() ? tr("账号 · 离线")
                                                  : tr("%1（离线）").arg(username));
  loadAccountAvatar(avatarUrl);
  updateActionEnablement();
}

void MainWindow::setManualModeBanner(bool visible) {
  if (manualModeBanner_) manualModeBanner_->setVisible(visible);
}

void MainWindow::setStatusBusy(bool busy) {
  busy_ = busy;
  statusBar_->setBusy(busy);
  updateActionEnablement();
}

void MainWindow::setToolchainStatus(const QString& text) {
  statusBar_->setToolchainStatus(text);
}

void MainWindow::setToolchainName(const QString& name) {
  statusBar_->setToolchainName(name);
}

void MainWindow::setNetworkStatus(const QString& text) {
  statusBar_->setNetworkStatus(text);
}

void MainWindow::setNetworkErrorActive(bool active) {
  if (retryNetworkAction_) retryNetworkAction_->setVisible(active);
  accountNetworkError_ = active;
  if (accountChip_) {
    accountChip_->setProperty("networkError", active);
    if (auto* s = accountChip_->style()) {
      s->unpolish(accountChip_);
      s->polish(accountChip_);
    }
  }
  updateAccountButtonIcon(active);
}

void MainWindow::updateAccountButtonIcon(bool networkError) {
  Q_UNUSED(networkError);
  refreshAccountChip();
}

void MainWindow::refreshAccountChip() {
  if (accountToolbarAvatar_)
    accountToolbarAvatar_->setPixmap(makeCircularAvatar(kToolbarAvatarSize));
  if (accountMenuAvatarLabel_)
    accountMenuAvatarLabel_->setPixmap(makeCircularAvatar(kMenuAvatarSize));
}

void MainWindow::loadAccountAvatar(const QString& url) {
  accountAvatarUrl_ = url;
  if (avatarReply_) {
    avatarReply_->abort();
    avatarReply_->deleteLater();
    avatarReply_ = nullptr;
  }
  if (url.isEmpty()) {
    accountAvatar_ = QPixmap();
    refreshAccountChip();
    return;
  }
  if (!avatarNam_) {
    refreshAccountChip();
    return;
  }
  QNetworkRequest req{QUrl(url)};
  req.setRawHeader("User-Agent", "AlgoIDE");
  avatarReply_ = avatarNam_->get(req);
  connect(avatarReply_, &QNetworkReply::finished, this, [this]() {
    auto* reply = avatarReply_;
    avatarReply_ = nullptr;
    if (!reply) return;
    const QByteArray data = reply->readAll();
    const bool ok = reply->error() == QNetworkReply::NoError;
    reply->deleteLater();
    if (!ok) {
      refreshAccountChip();
      return;
    }
    QPixmap pm;
    if (pm.loadFromData(data)) {
      accountAvatar_ = pm;
    }
    refreshAccountChip();
  });
}

QPixmap MainWindow::makeCircularAvatar(int size) const {
  QPixmap dest(size, size);
  dest.fill(Qt::transparent);
  QPainter p(&dest);
  p.setRenderHint(QPainter::Antialiasing, true);
  QPainterPath clip;
  clip.addEllipse(1, 1, size - 2, size - 2);
  p.setClipPath(clip);
  if (!accountAvatar_.isNull()) {
    p.drawPixmap(QRect(1, 1, size - 2, size - 2), accountAvatar_);
  } else {
    p.fillPath(clip, QColor(accountOffline_ ? 0x3A3A38 : 0x2A2A28));
    p.setPen(QColor(0xC8C8C4));
    QFont font = p.font();
    font.setPixelSize(qMax(12, size / 2));
    font.setBold(true);
    p.setFont(font);
    QString letter = QStringLiteral("?");
    if (accountMenuNameLabel_) {
      const QString name = accountMenuNameLabel_->text();
      for (const QChar& ch : name) {
        if (ch.isLetterOrNumber()) {
          letter = QString(ch);
          break;
        }
      }
    }
    p.drawText(QRect(0, 0, size, size), Qt::AlignCenter, letter);
  }
  p.setClipping(false);
  const bool error = accountNetworkError_;
  QPen pen(error ? alg::theme::hard() : QColor(0x444440));
  pen.setWidth(error ? 2 : 1);
  p.setPen(pen);
  p.setBrush(Qt::NoBrush);
  p.drawEllipse(1, 1, size - 2, size - 2);
  return dest;
}
