#include "ui/main_window.h"

#include <QAction>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>
#include <QSplitter>
#include <QTabWidget>
#include <QToolBar>
#include <QVBoxLayout>

#include "infra/log_service.h"
#include "ui/code_editor_view.h"
#include "ui/error_banner.h"
#include "ui/login_widget.h"
#include "ui/output_panel.h"
#include "ui/problem_detail_panel.h"
#include "ui/problems_panel.h"
#include "ui/session_dialog.h"
#include "ui/status_bar.h"
#include "ui/test_panel.h"
#include "ui/theme_palette.h"
#include "ui/toolchain_overlay.h"

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
  setWindowTitle(tr("AlgoIDE"));
  resize(1360, 860);
  buildUi();
  LOG_INFO("MainWindow created");
}

void MainWindow::buildUi() {
  errorBanner_ = new alg::ErrorBanner(this);
  sessionDialog_ = new alg::SessionDialog(this);
  loginWidget_ = new alg::ui::LoginWidget(this);
  toolchainOverlay_ = new alg::ToolchainOverlay(this);
  problemsPanel_ = new alg::ProblemsPanel(this);
  editor_ = new alg::CodeEditorView(this);
  detailPanel_ = new alg::ProblemDetailPanel(this);
  outputPanel_ = new alg::OutputPanel(this);
  testPanel_ = new alg::TestPanel(this);

  auto* topSplitter = new QSplitter(Qt::Horizontal, this);
  topSplitter->addWidget(problemsPanel_);
  topSplitter->addWidget(editor_);
  topSplitter->addWidget(detailPanel_);
  topSplitter->setStretchFactor(0, 0);
  topSplitter->setStretchFactor(1, 1);
  topSplitter->setStretchFactor(2, 0);
  topSplitter->setSizes({280, 620, 360});

  auto* bottomTabs = new QTabWidget(this);
  bottomTabs->addTab(outputPanel_, tr("输出"));
  bottomTabs->addTab(testPanel_, tr("测试"));

  auto* verticalSplitter = new QSplitter(Qt::Vertical, this);
  verticalSplitter->addWidget(topSplitter);
  verticalSplitter->addWidget(bottomTabs);
  verticalSplitter->setStretchFactor(0, 3);
  verticalSplitter->setStretchFactor(1, 1);
  verticalSplitter->setSizes({560, 260});
  verticalSplitter->setHandleWidth(1);
  verticalSplitter->setStyleSheet(
      QStringLiteral("QSplitter::handle { background: %1; }").arg(alg::theme::bg3().name()));

  auto* central = new QWidget(this);
  auto* centralLayout = new QVBoxLayout(central);
  centralLayout->setContentsMargins(0, 0, 0, 0);
  centralLayout->setSpacing(0);
  centralLayout->addWidget(errorBanner_);
  centralLayout->addWidget(verticalSplitter, 1);
  setCentralWidget(central);

  // 工具栏：运行 / 测试
  auto* toolbar = addToolBar(tr("运行"));
  toolbar->setMovable(false);
  auto* runAction = toolbar->addAction(tr("运行 (F5)"));
  auto* testAction = toolbar->addAction(tr("测试 (F6)"));
  runAction->setShortcut(QKeySequence(Qt::Key_F5));
  testAction->setShortcut(QKeySequence(Qt::Key_F6));
  connect(runAction, &QAction::triggered, this,
          [this]() { emit runRequested(outputPanel_->customInput()); });
  connect(testAction, &QAction::triggered, this, [this]() { emit testRequested(); });

  // 菜单：账号（登录 / 退出登录）
  auto* accountMenu = menuBar()->addMenu(tr("账号(&A)"));
  loginAction_ = accountMenu->addAction(tr("登录…(&L)"));
  webLoginAction_ = accountMenu->addAction(tr("内嵌浏览器登录（WebEngine）…(&W)"));
  logoutAction_ = accountMenu->addAction(tr("退出登录(&O)"));
  logoutAction_->setEnabled(false);
  connect(loginAction_, &QAction::triggered, this, [this]() { emit loginRequested(); });
  connect(webLoginAction_, &QAction::triggered, this, [this]() { emit webLoginRequested(); });
  connect(logoutAction_, &QAction::triggered, this, [this]() { emit logoutRequested(); });

  statusBar_ = new alg::StatusBar(this);
  setStatusBar(statusBar_);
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

alg::SessionDialog* MainWindow::sessionDialog() const {
  return sessionDialog_;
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
  webLoginAction_->setEnabled(username.isEmpty());
  logoutAction_->setEnabled(!username.isEmpty());
}

void MainWindow::setToolchainStatus(const QString& text) {
  statusBar_->setToolchainStatus(text);
}
