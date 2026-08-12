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
#include "ui/status_bar.h"
#include "ui/test_panel.h"
#include "ui/toolchain_overlay.h"

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
  setWindowTitle(tr("AlgoIDE"));
  resize(1360, 860);
  setMinimumSize(1024, 700);  // 1366x768 / 2560x1440 下均不溢出、不可压缩到不可用
  buildUi();
  LOG_INFO("MainWindow created");
}

void MainWindow::buildUi() {
  errorBanner_ = new alg::ErrorBanner(this);
  loginWidget_ = new alg::ui::LoginWidget(this);
  toolchainOverlay_ = new alg::ToolchainOverlay(this);
  problemsPanel_ = new alg::ProblemsPanel(this);
  problemsPanel_->setMinimumWidth(240);  // 侧栏不可压扁
  editor_ = new alg::CodeEditorView(this);
  detailPanel_ = new alg::ProblemDetailPanel(this);
  detailPanel_->setMinimumWidth(280);  // 详情不可压扁
  outputPanel_ = new alg::OutputPanel(this);
  testPanel_ = new alg::TestPanel(this);

  topSplitter_ = new QSplitter(Qt::Horizontal, this);
  topSplitter_->addWidget(problemsPanel_);
  topSplitter_->addWidget(editor_);
  topSplitter_->addWidget(detailPanel_);
  topSplitter_->setStretchFactor(0, 0);
  topSplitter_->setStretchFactor(1, 1);
  topSplitter_->setStretchFactor(2, 0);
  topSplitter_->setSizes({280, 620, 360});
  for (int i = 0; i < topSplitter_->count(); ++i) {
    topSplitter_->setCollapsible(i, false);
    topSplitter_->handle(i)->installEventFilter(this);
  }

  auto* bottomTabs = new QTabWidget(this);
  bottomTabs->addTab(outputPanel_, tr("输出"));
  bottomTabs->addTab(testPanel_, tr("测试"));

  verticalSplitter_ = new QSplitter(Qt::Vertical, this);
  verticalSplitter_->addWidget(topSplitter_);
  verticalSplitter_->addWidget(bottomTabs);
  verticalSplitter_->setStretchFactor(0, 3);
  verticalSplitter_->setStretchFactor(1, 1);
  verticalSplitter_->setSizes({560, 260});
  verticalSplitter_->setHandleWidth(3);  // 手柄宽度走代码，配色走 theme.qss
  for (int i = 0; i < verticalSplitter_->count(); ++i) {
    verticalSplitter_->setCollapsible(i, false);
    verticalSplitter_->handle(i)->installEventFilter(this);
  }

  auto* central = new QWidget(this);
  auto* centralLayout = new QVBoxLayout(central);
  centralLayout->setContentsMargins(0, 0, 0, 0);
  centralLayout->setSpacing(0);
  centralLayout->addWidget(errorBanner_);
  centralLayout->addWidget(verticalSplitter_, 1);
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

  // 菜单：账号（登录 / 退出登录）——登录唯一入口为 WebEngine 登录（LoginWidget）
  auto* accountMenu = menuBar()->addMenu(tr("账号(&A)"));
  loginAction_ = accountMenu->addAction(tr("登录…(&L)"));
  logoutAction_ = accountMenu->addAction(tr("退出登录(&O)"));
  logoutAction_->setEnabled(false);
  connect(loginAction_, &QAction::triggered, this, [this]() { emit loginRequested(); });
  connect(logoutAction_, &QAction::triggered, this, [this]() { emit logoutRequested(); });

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
}

void MainWindow::setToolchainStatus(const QString& text) {
  statusBar_->setToolchainStatus(text);
}

void MainWindow::setNetworkStatus(const QString& text) {
  statusBar_->setNetworkStatus(text);
}
