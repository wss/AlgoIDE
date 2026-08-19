#include "ui/login_widget.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QScreen>
#include <QPushButton>
#include <QVBoxLayout>
#include <QGuiApplication>

#include "ui/theme_palette.h"

namespace alg::ui {

LoginWidget::LoginWidget(QWidget* parent) : QWidget(parent) {
  setWindowFlag(Qt::Window);
  setObjectName(QStringLiteral("loginWidget"));
  setWindowTitle(tr("登录 LeetCode"));
  // 登录页是网页内容，外层收敛为“只容纳登录卡片 + 少量安全边距”的尺寸
  resize(620, 720);
  setMinimumSize(560, 660);

  auto* root = new QVBoxLayout(this);
  root->setContentsMargins(8, 8, 8, 8);
  root->setSpacing(6);

  auto* header = new QHBoxLayout;
  stateLabel_ = new QLabel(this);
  stateLabel_->setObjectName(QStringLiteral("loginStateLabel"));
  usernameLabel_ = new QLabel(this);
  usernameLabel_->setObjectName(QStringLiteral("loginUsernameLabel"));
  header->addWidget(stateLabel_);
  header->addStretch(1);
  header->addWidget(usernameLabel_);
  root->addLayout(header);

  webContainer_ = new QFrame(this);
  webContainer_->setObjectName(QStringLiteral("loginWebFrame"));
  webContainer_->setAttribute(Qt::WA_StyledBackground, true);
  webLayout_ = new QVBoxLayout(webContainer_);
  webLayout_->setContentsMargins(0, 0, 0, 0);
  webLayout_->setSpacing(0);
  root->addWidget(webContainer_, 1);

  errorLabel_ = new QLabel(this);
  errorLabel_->setObjectName(QStringLiteral("loginErrorLabel"));
  errorLabel_->setWordWrap(true);
  errorLabel_->hide();
  root->addWidget(errorLabel_);

  auto* buttons = new QHBoxLayout;
  buttons->addStretch(1);

  connectButton_ = new QPushButton(tr("刷新登录页"), this);
  connectButton_->setObjectName(QStringLiteral("loginConnectButton"));

  retryButton_ = new QPushButton(tr("重新登录"), this);
  retryButton_->setObjectName(QStringLiteral("loginRetryButton"));

  logoutButton_ = new QPushButton(tr("退出登录"), this);
  logoutButton_->setObjectName(QStringLiteral("loginLogoutButton"));

  buttons->addWidget(connectButton_);
  buttons->addWidget(retryButton_);
  buttons->addWidget(logoutButton_);
  root->addLayout(buttons);

  connect(connectButton_, &QPushButton::clicked, this, &LoginWidget::connectRequested);
  connect(logoutButton_, &QPushButton::clicked, this, &LoginWidget::logoutRequested);
  connect(retryButton_, &QPushButton::clicked, this, &LoginWidget::retryRequested);

  refreshTheme();
  updateUi();
}

void LoginWidget::refreshTheme() {
  if (stateLabel_) {
    stateLabel_->setStyleSheet(
        QStringLiteral("font-weight: 600; font-size: 14px; color: %1;").arg(theme::text0().name()));
  }
  if (usernameLabel_) {
    usernameLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::text1().name()));
  }
  if (webContainer_) {
    webContainer_->setStyleSheet(QStringLiteral(
        "#loginWebFrame {"
        "  background: %1;"
        "  border: 1px solid %2;"
        "  border-radius: 12px;"
        "}")
                                     .arg(theme::bg0().name(), theme::bg3().name()));
  }
  if (errorLabel_) {
    errorLabel_->setStyleSheet(
        QStringLiteral("color: %1; padding: 4px 0;").arg(theme::hard().name()));
  }
  const QString primaryBtn = QStringLiteral(
      "QPushButton { background:%1; color:%2; border:1px solid %1; font-weight:700; "
      "padding:5px 14px; }"
      "QPushButton:hover { background:%3; }")
                                   .arg(theme::solid().name(), theme::solidInk().name(),
                                        theme::text0().name());
  if (connectButton_) connectButton_->setStyleSheet(primaryBtn);
  if (retryButton_) retryButton_->setStyleSheet(primaryBtn);
  if (logoutButton_) {
    logoutButton_->setStyleSheet(
        QStringLiteral(
            "QPushButton { background:transparent; color:%1; border:1px solid %1; padding:5px 14px; }"
            "QPushButton:hover { background:%2; }")
            .arg(theme::hard().name(), theme::bg2().name()));
  }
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

  // DPI 稳定定位：每次打开都以主窗口中心为锚点重置位置
  if (QWidget* host = parentWidget()) {
    const QRect hostRect = host->frameGeometry();
    QScreen* screen = QGuiApplication::screenAt(hostRect.center());
    if (!screen) screen = QGuiApplication::primaryScreen();

    const QRect avail = screen ? screen->availableGeometry() : QRect();
    QSize target = size();
    if (avail.isValid()) {
      const int w = qMin(target.width(),
                           qMax(560, static_cast<int>(avail.width() * 0.75)));
      const int h = qMin(target.height(),
                           qMax(660, static_cast<int>(avail.height() * 0.8)));
      target.setWidth(w);
      target.setHeight(h);
    }
    resize(target);
    const QPoint center = hostRect.center();
    move(center.x() - target.width() / 2, center.y() - target.height() / 2);
  }

  if (state_ == alg::lc::LoginState::NotLoggedIn ||
      state_ == alg::lc::LoginState::SessionExpired ||
      state_ == alg::lc::LoginState::NetworkError) {
    emit connectRequested();
  }
}

void LoginWidget::updateUi() {
  const bool showWeb = state_ != alg::lc::LoginState::LoggedIn;
  webContainer_->setVisible(showWeb);

  switch (state_) {
    case alg::lc::LoginState::NotLoggedIn:
      // 只保留登录网页区域：外层提示/按钮不再占用高度
      stateLabel_->hide();
      usernameLabel_->hide();
      connectButton_->hide();
      logoutButton_->hide();
      retryButton_->hide();
      break;
    case alg::lc::LoginState::LoggingIn:
      stateLabel_->hide();
      usernameLabel_->hide();
      connectButton_->hide();
      logoutButton_->hide();
      retryButton_->hide();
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
      stateLabel_->show();
      usernameLabel_->hide();
      connectButton_->hide();
      logoutButton_->hide();
      retryButton_->show();
      break;
    case alg::lc::LoginState::NetworkError:
      stateLabel_->setText(tr("网络错误"));
      stateLabel_->show();
      usernameLabel_->hide();
      connectButton_->hide();
      logoutButton_->hide();
      retryButton_->show();
      break;
  }

  // 登录窗极简化：底部错误文案不再显示（错误仍通过日志/状态流保留）
  Q_UNUSED(error_);
  errorLabel_->hide();
}

}  // namespace alg::ui
