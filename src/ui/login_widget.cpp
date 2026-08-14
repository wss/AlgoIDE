#include "ui/login_widget.h"

#include <QFrame>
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
  setMinimumSize(880, 600);

  auto* root = new QVBoxLayout(this);
  root->setContentsMargins(12, 10, 12, 12);
  root->setSpacing(8);

  auto* header = new QHBoxLayout;
  stateLabel_ = new QLabel(this);
  stateLabel_->setObjectName(QStringLiteral("loginStateLabel"));
  stateLabel_->setStyleSheet(
      QStringLiteral("font-weight: 600; font-size: 14px; color: %1;").arg(theme::text0().name()));
  usernameLabel_ = new QLabel(this);
  usernameLabel_->setObjectName(QStringLiteral("loginUsernameLabel"));
  usernameLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::text1().name()));
  header->addWidget(stateLabel_);
  header->addStretch(1);
  header->addWidget(usernameLabel_);
  root->addLayout(header);

  webContainer_ = new QFrame(this);
  webContainer_->setObjectName(QStringLiteral("loginWebFrame"));
  webLayout_ = new QVBoxLayout(webContainer_);
  webLayout_->setContentsMargins(0, 0, 0, 0);
  webLayout_->setSpacing(0);
  root->addWidget(webContainer_, 1);

  errorLabel_ = new QLabel(this);
  errorLabel_->setObjectName(QStringLiteral("loginErrorLabel"));
  errorLabel_->setWordWrap(true);
  errorLabel_->setStyleSheet(QStringLiteral("color: %1; padding: 4px 0;").arg(theme::hard().name()));
  errorLabel_->hide();
  root->addWidget(errorLabel_);

  auto* buttons = new QHBoxLayout;
  buttons->addStretch(1);

  connectButton_ = new QPushButton(tr("刷新登录页"), this);
  connectButton_->setObjectName(QStringLiteral("loginConnectButton"));
  connectButton_->setStyleSheet(
      QStringLiteral(
          "QPushButton { background:%1; color:%2; border:1px solid %1; font-weight:700; "
          "padding:5px 14px; }"
          "QPushButton:hover { background:%3; }")
          .arg(theme::solid().name(), theme::solidInk().name(), theme::text0().name()));

  retryButton_ = new QPushButton(tr("重新登录"), this);
  retryButton_->setObjectName(QStringLiteral("loginRetryButton"));
  retryButton_->setStyleSheet(connectButton_->styleSheet());

  logoutButton_ = new QPushButton(tr("退出登录"), this);
  logoutButton_->setObjectName(QStringLiteral("loginLogoutButton"));
  logoutButton_->setStyleSheet(
      QStringLiteral(
          "QPushButton { background:transparent; color:%1; border:1px solid %1; padding:5px 14px; }"
          "QPushButton:hover { background:%2; }")
          .arg(theme::hard().name(), theme::bg2().name()));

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
  if (!webView || !webLayout_) return;
  // 幂等：重复触发 connectRequested（如登录中点击"刷新登录页"）时不再重复嵌入。
  if (webLayout_->indexOf(webView) >= 0) return;
  webView->setParent(webContainer_);
  webLayout_->addWidget(webView, 1);
  webView->show();
}

void LoginWidget::setLoginState(alg::lc::LoginState state) {
  if (state_ != state) error_.clear();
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
  if (state_ == alg::lc::LoginState::NotLoggedIn ||
      state_ == alg::lc::LoginState::SessionExpired ||
      state_ == alg::lc::LoginState::NetworkError) {
    emit connectRequested();
  }
}

void LoginWidget::updateUi() {
  const bool hasError = !error_.isEmpty();
  const bool showWeb = state_ != alg::lc::LoginState::LoggedIn;
  webContainer_->setVisible(showWeb);

  switch (state_) {
    case alg::lc::LoginState::NotLoggedIn:
      stateLabel_->setText(tr("请在下方完成 LeetCode 登录"));
      connectButton_->show();
      connectButton_->setEnabled(true);
      logoutButton_->hide();
      retryButton_->hide();
      usernameLabel_->clear();
      break;
    case alg::lc::LoginState::LoggingIn:
      stateLabel_->setText(tr("登录中… 完成网页登录后将自动获取会话"));
      connectButton_->show();
      logoutButton_->hide();
      retryButton_->hide();
      usernameLabel_->clear();
      break;
    case alg::lc::LoginState::LoggedIn:
      // 成功页不再保留：关闭登录窗，由主窗口气泡提示
      connectButton_->hide();
      logoutButton_->hide();
      retryButton_->hide();
      usernameLabel_->setText(username_.isEmpty() ? QString() : tr("用户：%1").arg(username_));
      stateLabel_->setText(tr("已登录 LeetCode"));
      hide();
      break;
    case alg::lc::LoginState::SessionExpired:
      stateLabel_->setText(tr("会话失效，请重新登录"));
      connectButton_->hide();
      logoutButton_->hide();
      retryButton_->show();
      usernameLabel_->clear();
      break;
    case alg::lc::LoginState::NetworkError:
      stateLabel_->setText(tr("网络错误"));
      connectButton_->hide();
      logoutButton_->hide();
      retryButton_->show();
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
