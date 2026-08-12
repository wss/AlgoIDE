#include "ui/main_window.h"

#include <QAction>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QSplitter>
#include <QStatusBar>
#include <QVBoxLayout>

#include "infra/log_service.h"
#include "ui/error_banner.h"
#include "ui/problem_detail_panel.h"
#include "ui/problems_panel.h"
#include "ui/session_dialog.h"
#include "ui/theme_palette.h"

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
  setWindowTitle(tr("AlgoIDE"));
  resize(1200, 800);
  buildUi();
  statusBar()->showMessage(tr("Ready — C++17 | MinGW"));
  LOG_INFO("MainWindow created");
}

void MainWindow::buildUi() {
  errorBanner_ = new alg::ErrorBanner(this);
  sessionDialog_ = new alg::SessionDialog(this);
  problemsPanel_ = new alg::ProblemsPanel(this);
  detailPanel_ = new alg::ProblemDetailPanel(this);

  auto* splitter = new QSplitter(Qt::Horizontal, this);
  splitter->addWidget(problemsPanel_);
  splitter->addWidget(detailPanel_);
  splitter->setStretchFactor(0, 0);  // 左栏固定宽度优先
  splitter->setStretchFactor(1, 1);
  splitter->setSizes({320, 880});
  splitter->setHandleWidth(1);
  splitter->setStyleSheet(
      QStringLiteral("QSplitter::handle { background: %1; }").arg(alg::theme::bg3().name()));

  auto* central = new QWidget(this);
  auto* centralLayout = new QVBoxLayout(central);
  centralLayout->setContentsMargins(0, 0, 0, 0);
  centralLayout->setSpacing(0);
  centralLayout->addWidget(errorBanner_);
  centralLayout->addWidget(splitter, 1);
  setCentralWidget(central);

  // 顶部菜单：账号（登录 / 退出登录）
  auto* accountMenu = menuBar()->addMenu(tr("账号(&A)"));
  loginAction_ = accountMenu->addAction(tr("登录…(&L)"));
  logoutAction_ = accountMenu->addAction(tr("退出登录(&O)"));
  logoutAction_->setEnabled(false);
  connect(loginAction_, &QAction::triggered, this, [this]() { emit loginRequested(); });
  connect(logoutAction_, &QAction::triggered, this, [this]() { emit logoutRequested(); });

  sessionStatusLabel_ = new QLabel(tr("未登录"), this);
  sessionStatusLabel_->setStyleSheet(
      QStringLiteral("color: %1; padding: 0 8px;").arg(alg::theme::text1().name()));
  statusBar()->addPermanentWidget(sessionStatusLabel_, 0);
}

alg::ProblemsPanel* MainWindow::problemsPanel() const {
  return problemsPanel_;
}

alg::ProblemDetailPanel* MainWindow::detailPanel() const {
  return detailPanel_;
}

alg::SessionDialog* MainWindow::sessionDialog() const {
  return sessionDialog_;
}

alg::ErrorBanner* MainWindow::errorBanner() const {
  return errorBanner_;
}

void MainWindow::setSessionStatus(const QString& username) {
  const bool loggedIn = !username.isEmpty();
  sessionStatusLabel_->setText(loggedIn ? tr("已登录：%1").arg(username) : tr("未登录"));
  loginAction_->setEnabled(!loggedIn);
  logoutAction_->setEnabled(loggedIn);
}
