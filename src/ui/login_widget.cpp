#include "ui/login_widget.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include "ui/theme_palette.h"

namespace alg::ui {

LoginWidget::LoginWidget(QWidget* parent) : QWidget(parent) {
  setWindowFlag(Qt::Window);
  setWindowTitle(tr("登录 LeetCode"));
  resize(1000, 720);

  auto* root = new QVBoxLayout(this);
  root->setContentsMargins(16, 12, 16, 12);
  root->setSpacing(10);

  auto* header = new QHBoxLayout;
  stateLabel_ = new QLabel(this);
  stateLabel_->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 15px;"));
  usernameLabel_ = new QLabel(this);
  header->addWidget(stateLabel_);
  header->addStretch(1);
  header->addWidget(usernameLabel_);
  root->addLayout(header);

  webContainer_ = new QWidget(this);
  webLayout_ = new QVBoxLayout(webContainer_);
  webLayout_->setContentsMargins(0, 0, 0, 0);
  webContainer_->hide();
  root->addWidget(webContainer_, 1);

  errorLabel_ = new QLabel(this);
  errorLabel_->setWordWrap(true);
  errorLabel_->setStyleSheet(QStringLiteral("color: %1; padding: 6px;").arg(theme::hard().name()));
  errorLabel_->hide();
  root->addWidget(errorLabel_);

  auto* buttons = new QHBoxLayout;
  buttons->addStretch(1);
  connectButton_ = new QPushButton(tr("Connect LeetCode"), this);
  retryButton_ = new QPushButton(tr("Retry"), this);
  logoutButton_ = new QPushButton(tr("Logout"), this);
  buttons->addWidget(connectButton_);
  buttons->addWidget(retryButton_);
  buttons->addWidget(logoutButton_);
  root->addLayout(buttons);

  connect(connectButton_, &QPushButton::clicked, this, &LoginWidget::connectRequested);
  connect(logoutButton_, &QPushButton::clicked, this, &LoginWidget::logoutRequested);
  connect(retryButton_, &QPushButton::clicked, this, &LoginWidget::retryRequested);

  updateUi();
}

void LoginWidget::attachWebView(QWidget* webView) {
  if (webView && webLayout_) webLayout_->addWidget(webView);
}

void LoginWidget::setLoginState(alg::lc::LoginState state) {
  state_ = state;
  updateUi();
}

void LoginWidget::setUsername(const QString& username) {
  username_ = username;
  updateUi();
}

void LoginWidget::showError(const QString& message) {
  error_ = message;
  updateUi();
}

void LoginWidget::open() {
  show();
  raise();
  activateWindow();
}

void LoginWidget::updateUi() {
  const bool hasError = !error_.isEmpty();

  switch (state_) {
    case alg::lc::LoginState::NotLoggedIn:
      stateLabel_->setText(tr("未登录"));
      connectButton_->show();
      connectButton_->setEnabled(true);
      logoutButton_->hide();
      retryButton_->hide();
      webContainer_->hide();
      usernameLabel_->clear();
      break;
    case alg::lc::LoginState::LoggingIn:
      stateLabel_->setText(tr("登录中… 请在窗口中完成网页登录"));
      connectButton_->hide();
      logoutButton_->hide();
      retryButton_->hide();
      webContainer_->show();
      usernameLabel_->clear();
      break;
    case alg::lc::LoginState::LoggedIn:
      stateLabel_->setText(tr("✓ LeetCode Connected"));
      connectButton_->hide();
      logoutButton_->show();
      retryButton_->hide();
      webContainer_->hide();
      usernameLabel_->setText(username_.isEmpty() ? QString() : tr("用户：%1").arg(username_));
      break;
    case alg::lc::LoginState::SessionExpired:
      stateLabel_->setText(tr("会话失效"));
      connectButton_->hide();
      logoutButton_->hide();
      retryButton_->show();
      webContainer_->hide();
      usernameLabel_->clear();
      break;
    case alg::lc::LoginState::NetworkError:
      stateLabel_->setText(tr("网络错误"));
      connectButton_->hide();
      logoutButton_->hide();
      retryButton_->show();
      webContainer_->hide();
      usernameLabel_->clear();
      break;
  }

  if (hasError && state_ != alg::lc::LoginState::NotLoggedIn) {
    errorLabel_->setText(error_);
    errorLabel_->show();
  } else {
    errorLabel_->hide();
  }
}

}  // namespace alg::ui
