#include "ui/main_window.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCoreApplication>
#include <QFileInfo>
#include <QFrame>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QSizePolicy>
#include <QSplitter>
#include <QStyle>
#include <QTabWidget>
#include <QTextCursor>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

#include "infra/log_service.h"
#include "ui/code_editor_view.h"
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
#include "ui/toolchain_overlay.h"

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
  setWindowTitle(tr("AlgoIDE"));
  resize(1360, 860);
  setMinimumSize(1024, 700);  // 1366x768 / 2560x1440 下均不溢出、不可压缩到不可用
  buildUi();
  buildMenuAndShortcuts();
  LOG_INFO("MainWindow created");
}

void MainWindow::buildUi() {
  loginWidget_ = new alg::ui::LoginWidget(this);
  toolchainOverlay_ = new alg::ToolchainOverlay(this);
  problemsPanel_ = new alg::ProblemsPanel(this);
  problemsPanel_->setMinimumWidth(240);  // 侧栏不可压扁
  editor_ = new alg::CodeEditorView(this);
  detailPanel_ = new alg::ProblemDetailPanel(this);
  detailPanel_->setMinimumWidth(280);  // 详情不可压扁
  outputPanel_ = new alg::OutputPanel(this);
  testPanel_ = new alg::TestPanel(this);
  submitPanel_ = new alg::SubmitPanel(this);
  logPanel_ = new alg::LogPanel(this);

  auto* editorPanel = new QFrame(this);
  editorPanel->setObjectName(QStringLiteral("editorPanel"));
  auto* editorLayout = new QVBoxLayout(editorPanel);
  editorLayout->setContentsMargins(10, 8, 10, 0);
  editorLayout->setSpacing(0);
  auto* editorTitle = new QLabel(tr("EDITOR"), editorPanel);
  editorTitle->setObjectName(QStringLiteral("panelTitle"));
  editorTitle->setProperty("fileTitle", true);
  editorLayout->addWidget(editorTitle);
  editorLayout->addWidget(editor_, 1);
  // 查找/替换条：嵌入编辑器面板底部（默认隐藏，Ctrl+F / Ctrl+H 打开）
  findBar_ = new alg::FindBar(editorPanel);
  editor_->setFindBar(findBar_);
  editorLayout->addWidget(findBar_);

  connect(editor_, &alg::CodeEditorView::filePathChanged, this,
          [editorTitle](const QString& filePath) {
            const QString base = QFileInfo(filePath).fileName();
            editorTitle->setText(base.isEmpty() ? MainWindow::tr("EDITOR")
                                                : MainWindow::tr("EDITOR — %1").arg(base));
          });

  topSplitter_ = new QSplitter(Qt::Horizontal, this);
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
  bottomTabs_->addTab(outputPanel_, tr("Output"));
  bottomTabs_->addTab(testPanel_, tr("Test"));
  bottomTabs_->addTab(submitPanel_, tr("Submit"));
  bottomTabs_->addTab(logPanel_, tr("Log"));

  verticalSplitter_ = new QSplitter(Qt::Vertical, this);
  verticalSplitter_->addWidget(topSplitter_);
  verticalSplitter_->addWidget(bottomTabs_);
  verticalSplitter_->setStretchFactor(0, 3);
  verticalSplitter_->setStretchFactor(1, 1);
  verticalSplitter_->setSizes({560, 260});
  verticalSplitter_->setHandleWidth(1);
  for (int i = 0; i < verticalSplitter_->count(); ++i) {
    verticalSplitter_->setCollapsible(i, false);
    verticalSplitter_->handle(i)->installEventFilter(this);
  }

  auto* central = new QWidget(this);
  auto* centralLayout = new QVBoxLayout(central);
  centralLayout->setContentsMargins(0, 0, 0, 0);
  centralLayout->setSpacing(0);
  centralLayout->addWidget(verticalSplitter_, 1);
  setCentralWidget(central);

  // 顶部居中气泡：叠在 central 上，不占布局高度
  errorBanner_ = new alg::ErrorBanner(central);
  errorBanner_->raise();

  // 工具栏：Run / Test / Submit（左）+ 账号芯片（右）
  auto* toolbar = addToolBar(tr("运行"));
  toolbar->setMovable(false);
  toolbar->setObjectName(QStringLiteral("mainToolBar"));
  runAction_ = toolbar->addAction(tr("Run"));
  testAction_ = toolbar->addAction(tr("Test"));
  submitAction_ = toolbar->addAction(tr("Submit"));
  if (auto* runBtn = qobject_cast<QToolButton*>(toolbar->widgetForAction(runAction_)))
    runBtn->setObjectName(QStringLiteral("primaryToolButton"));
  connect(runAction_, &QAction::triggered, this,
          [this]() { emit runRequested(outputPanel_->customInput()); });
  connect(testAction_, &QAction::triggered, this, [this]() { emit testRequested(); });
  connect(submitAction_, &QAction::triggered, this,
          [this]() { emit submitRequested(submitPanel_->autoTestEnabled()); });

  auto* spacer = new QWidget(toolbar);
  spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  toolbar->addWidget(spacer);

  accountButton_ = new QToolButton(toolbar);
  accountButton_->setObjectName(QStringLiteral("accountToolButton"));
  accountButton_->setPopupMode(QToolButton::InstantPopup);
  accountButton_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  accountButton_->setText(tr("账号 · 登录"));
  auto* accountMenu = new QMenu(accountButton_);
  retryNetworkAction_ = accountMenu->addAction(tr("立即重试"));
  retryNetworkAction_->setVisible(false);
  accountMenu->addSeparator();
  loginAction_ = accountMenu->addAction(tr("登录…"));
  logoutAction_ = accountMenu->addAction(tr("退出登录"));
  logoutAction_->setEnabled(false);
  accountButton_->setMenu(accountMenu);
  toolbar->addWidget(accountButton_);
  connect(loginAction_, &QAction::triggered, this, [this]() { emit loginRequested(); });
  connect(logoutAction_, &QAction::triggered, this, [this]() { emit logoutRequested(); });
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
  submitAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Enter")));  // 提交

  auto* editMenu = menuBar()->addMenu(tr("编辑(&E)"));
  auto* saveAction = editMenu->addAction(tr("保存"));
  saveAction->setShortcut(QKeySequence::Save);  // Ctrl+S
  connect(saveAction, &QAction::triggered, editor_, &alg::CodeEditorView::save);
  auto* findAction = editMenu->addAction(tr("查找…"));
  findAction->setShortcut(QKeySequence::Find);  // Ctrl+F
  connect(findAction, &QAction::triggered, this,
          [this]() { findBar_->open(false); });
  auto* replaceAction = editMenu->addAction(tr("替换…"));
  replaceAction->setShortcut(QKeySequence::Replace);  // Ctrl+H
  connect(replaceAction, &QAction::triggered, this,
          [this]() { findBar_->open(true); });

  auto* runMenu = menuBar()->addMenu(tr("运行(&R)"));
  runMenu->addAction(runAction_);
  runMenu->addAction(testAction_);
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

  // 视图：主题切换（纯 UI）
  auto* viewMenu = menuBar()->addMenu(tr("视图(&V)"));
  auto* themeGroup = new QActionGroup(this);
  themeGroup->setExclusive(true);
  auto* darkAction = viewMenu->addAction(tr("深色主题"));
  auto* lightAction = viewMenu->addAction(tr("浅色主题"));
  darkAction->setCheckable(true);
  lightAction->setCheckable(true);
  darkAction->setChecked(true);
  themeGroup->addAction(darkAction);
  themeGroup->addAction(lightAction);
  const auto applyTheme = [this](alg::theme::Mode mode) {
    if (auto* app = qobject_cast<QApplication*>(QCoreApplication::instance())) {
      alg::theme::applyApplicationTheme(*app, mode);
      editor_->refreshTheme();  // 高亮器/行号区/补全菜单配色联动
    }
  };
  connect(darkAction, &QAction::triggered, this,
          [applyTheme]() { applyTheme(alg::theme::Mode::Dark); });
  connect(lightAction, &QAction::triggered, this,
          [applyTheme]() { applyTheme(alg::theme::Mode::Light); });
  // 弹出前只刷菜单，避免 Windows 原生样式盖掉文字色
  for (QMenu* menu : findChildren<QMenu*>()) {
    connect(menu, &QMenu::aboutToShow, this, []() {
      if (auto* app = qobject_cast<QApplication*>(QCoreApplication::instance()))
        alg::theme::refreshMenus(*app);
    });
  }
}

void MainWindow::cycleBottomTab(int delta) {
  if (!bottomTabs_) return;
  const int count = bottomTabs_->count();
  if (count < 2) return;
  const int next = (bottomTabs_->currentIndex() + delta + count) % count;
  bottomTabs_->setCurrentIndex(next);
}

// 双击 splitter 手柄 → 复位到初始比例（交互细节：可复位到合理比例）
bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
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

void MainWindow::setSessionStatus(const QString& username) {
  statusBar_->setSessionStatus(username);
  loginAction_->setEnabled(username.isEmpty());
  logoutAction_->setEnabled(!username.isEmpty());
  if (!accountButton_) return;
  if (username.isEmpty())
    accountButton_->setText(tr("账号 · 登录"));
  else
    accountButton_->setText(tr("账号 · %1").arg(username));
}

void MainWindow::setToolchainStatus(const QString& text) {
  statusBar_->setToolchainStatus(text);
}

void MainWindow::setNetworkStatus(const QString& text) {
  statusBar_->setNetworkStatus(text);
}

void MainWindow::setNetworkErrorActive(bool active) {
  if (retryNetworkAction_) retryNetworkAction_->setVisible(active);
  if (!accountButton_) return;
  accountButton_->setProperty("networkError", active);
  if (auto* s = accountButton_->style()) {
    s->unpolish(accountButton_);
    s->polish(accountButton_);
  }
  updateAccountButtonIcon(active);
}

void MainWindow::updateAccountButtonIcon(bool networkError) {
  if (!accountButton_) return;
  if (!networkError) {
    accountButton_->setIcon(QIcon());
    return;
  }
  QPixmap pm(10, 10);
  pm.fill(Qt::transparent);
  QPainter painter(&pm);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setPen(Qt::NoPen);
  painter.setBrush(alg::theme::hard());
  painter.drawEllipse(1, 1, 8, 8);
  accountButton_->setIcon(QIcon(pm));
  accountButton_->setIconSize(QSize(8, 8));
}
