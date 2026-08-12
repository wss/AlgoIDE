#include <gtest/gtest.h>

#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QTest>

#include "providers/leetcode/leetcode_session_types.h"
#include "ui/login_widget.h"

using namespace alg::ui;

namespace {

// LoginWidget 五态 UI 映射测试（TDD 6.1：五态完整可测）。
// 通过 objectName 定位子控件，验证按钮显隐 / 文案 / 错误展示随状态切换。
class LoginWidgetTest : public ::testing::Test {
 protected:
  void SetUp() override {
    widget_ = new LoginWidget;
    widget_->show();
    QTest::qWait(10);  // 事件循环处理 show 后的布局
  }

  void TearDown() override { delete widget_; }

  QPushButton* btn(const char* name) const {
    return widget_->findChild<QPushButton*>(QString::fromLatin1(name));
  }
  QLabel* lbl(const char* name) const {
    return widget_->findChild<QLabel*>(QString::fromLatin1(name));
  }
  QWidget* webContainer() const {
    return widget_->findChild<QWidget*>(QStringLiteral("loginWebContainer"));
  }

  LoginWidget* widget_ = nullptr;
};

TEST_F(LoginWidgetTest, NotLoggedInShowsOnlyConnect) {
  EXPECT_TRUE(btn("loginConnectButton")->isVisible());
  EXPECT_FALSE(btn("loginRetryButton")->isVisible());
  EXPECT_FALSE(btn("loginLogoutButton")->isVisible());
  EXPECT_FALSE(webContainer()->isVisible());
  EXPECT_TRUE(lbl("loginStateLabel")->text().contains(QStringLiteral("未登录")));
}

TEST_F(LoginWidgetTest, LoggingInShowsWebView) {
  widget_->setLoginState(alg::lc::LoginState::LoggingIn);

  EXPECT_FALSE(btn("loginConnectButton")->isVisible());
  EXPECT_FALSE(btn("loginRetryButton")->isVisible());
  EXPECT_FALSE(btn("loginLogoutButton")->isVisible());
  EXPECT_TRUE(webContainer()->isVisible());
  EXPECT_TRUE(lbl("loginStateLabel")->text().contains(QStringLiteral("登录中")));
}

TEST_F(LoginWidgetTest, LoggedInShowsUsernameAndLogout) {
  widget_->setLoginState(alg::lc::LoginState::LoggedIn);
  widget_->setUsername(QStringLiteral("alice"));

  EXPECT_FALSE(btn("loginConnectButton")->isVisible());
  EXPECT_TRUE(btn("loginLogoutButton")->isVisible());
  EXPECT_FALSE(btn("loginRetryButton")->isVisible());
  EXPECT_FALSE(webContainer()->isVisible());
  EXPECT_TRUE(lbl("loginUsernameLabel")->text().contains(QStringLiteral("alice")));
}

TEST_F(LoginWidgetTest, ExpiredAndNetworkErrorShowRetry) {
  widget_->setLoginState(alg::lc::LoginState::SessionExpired);
  EXPECT_TRUE(btn("loginRetryButton")->isVisible());
  EXPECT_FALSE(btn("loginConnectButton")->isVisible());
  EXPECT_TRUE(lbl("loginStateLabel")->text().contains(QStringLiteral("会话失效")));

  widget_->setLoginState(alg::lc::LoginState::NetworkError);
  EXPECT_TRUE(btn("loginRetryButton")->isVisible());
  EXPECT_TRUE(lbl("loginStateLabel")->text().contains(QStringLiteral("网络错误")));
}

TEST_F(LoginWidgetTest, ErrorVisibleOnlyWithStateAndClearedOnTransition) {
  widget_->setLoginState(alg::lc::LoginState::NetworkError);
  widget_->showError(QStringLiteral("NETWORK_ERROR：无法连接 LeetCode"));
  EXPECT_TRUE(lbl("loginErrorLabel")->isVisible());
  EXPECT_TRUE(lbl("loginErrorLabel")->text().contains(QStringLiteral("NETWORK_ERROR")));

  // 状态切换应清除过期错误（错误随产生它的状态一起消失）
  widget_->setLoginState(alg::lc::LoginState::LoggedIn);
  EXPECT_FALSE(lbl("loginErrorLabel")->isVisible());
}

TEST_F(LoginWidgetTest, ButtonsEmitIntents) {
  QSignalSpy connectSpy(widget_, &LoginWidget::connectRequested);
  QSignalSpy logoutSpy(widget_, &LoginWidget::logoutRequested);
  QSignalSpy retrySpy(widget_, &LoginWidget::retryRequested);

  btn("loginConnectButton")->click();
  EXPECT_EQ(connectSpy.count(), 1);

  widget_->setLoginState(alg::lc::LoginState::SessionExpired);
  btn("loginRetryButton")->click();
  EXPECT_EQ(retrySpy.count(), 1);

  widget_->setLoginState(alg::lc::LoginState::LoggedIn);
  btn("loginLogoutButton")->click();
  EXPECT_EQ(logoutSpy.count(), 1);
}

}  // namespace
