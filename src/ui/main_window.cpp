#include "ui/main_window.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCoreApplication>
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
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

#include "infra/log_service.h"
#include "ui/code_editor_view.h"
#include "ui/error_banner.h"
#include "ui/login_widget.h"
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

  auto* editorPanel = new QFrame(this);
  editorPanel->setObjectName(QStringLiteral("editorPanel"));
  auto* editorLayout = new QVBoxLayout(editorPanel);
  editorLayout->setContentsMargins(10, 8, 10, 0);
  editorLayout->setSpacing(0);
  auto* editorTitle = new QLabel(tr("EDITOR"), editorPanel);
  editorTitle->setObjectName(QStringLiteral("panelTitle"));
  editorLayout->addWidget(editorTitle);
  editorLayout->addWidget(editor_, 1);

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

  auto* bottomTabs = new QTabWidget(this);
  bottomTabs->addTab(outputPanel_, tr("Output"));
  bottomTabs->addTab(testPanel_, tr("Test"));
  bottomTabs->addTab(submitPanel_, tr("Submit"));
  bottomTabs->addTab(new QWidget(this), tr("Log"));

  verticalSplitter_ = new QSplitter(Qt::Vertical, this);
  verticalSplitter_->addWidget(topSplitter_);
  verticalSplitter_->addWidget(bottomTabs);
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
  auto* runAction = toolbar->addAction(tr("Run"));
  auto* testAction = toolbar->addAction(tr("Test"));
  auto* submitAction = toolbar->addAction(tr("Submit"));
  runAction->setShortcut(QKeySequence(Qt::Key_F5));
  testAction->setShortcut(QKeySequence(Qt::Key_F6));
  submitAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Enter")));  // PRD 20.2
  if (auto* runBtn = qobject_cast<QToolButton*>(toolbar->widgetForAction(runAction)))
    runBtn->setObjectName(QStringLiteral("primaryToolButton"));
  connect(runAction, &QAction::triggered, this,
          [this]() { emit runRequested(outputPanel_->customInput()); });
  connect(testAction, &QAction::triggered, this, [this]() { emit testRequested(); });
  connect(submitAction, &QAction::triggered, this,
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
  connect(darkAction, &QAction::triggered, this, []() {
    if (auto* app = qobject_cast<QApplication*>(QCoreApplication::instance()))
      alg::theme::applyApplicationTheme(*app, alg::theme::Mode::Dark);
  });
  connect(lightAction, &QAction::triggered, this, []() {
    if (auto* app = qobject_cast<QApplication*>(QCoreApplication::instance()))
      alg::theme::applyApplicationTheme(*app, alg::theme::Mode::Light);
  });
  // 弹出前只刷菜单，避免 Windows 原生样式盖掉文字色
  for (QMenu* menu : findChildren<QMenu*>()) {
    connect(menu, &QMenu::aboutToShow, this, []() {
      if (auto* app = qobject_cast<QApplication*>(QCoreApplication::instance()))
        alg::theme::refreshMenus(*app);
    });
  }

  statusBar_ = new alg::StatusBar(this);
  setStatusBar(statusBar_);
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
