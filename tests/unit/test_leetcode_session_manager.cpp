#include <gtest/gtest.h>

#include <QSignalSpy>
#include <QTest>

#include "providers/leetcode/leetcode_client.h"
#include "providers/leetcode/leetcode_cookie.h"
#include "providers/leetcode/leetcode_session_manager.h"

using namespace alg::lc;

namespace {

LeetCodeCookie makeSessionCookie() {
  LeetCodeCookie c;
  c.name = QStringLiteral("LEETCODE_SESSION");
  c.value = QStringLiteral("fake-session");
  c.domain = QStringLiteral("leetcode.cn");
  c.path = QStringLiteral("/");
  c.secure = true;
  c.httpOnly = true;
  return c;
}

class FakeAuthClient : public LeetCodeClient {
 public:
  using LeetCodeClient::LeetCodeClient;

  void applyCookies(const QList<LeetCodeCookie>& cookies) override { applied = cookies; }
  void validateSession() override {
    ++validateCalls;
    emit validationFinished(nextResult);
  }
  void clearSession() override { cleared = true; }

  AuthResult nextResult;
  int validateCalls = 0;
  QList<LeetCodeCookie> applied;
  bool cleared = false;
};

}  // namespace

TEST(LeetCodeSessionManager, InitialStateIsNotLoggedIn) {
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client);
  EXPECT_FALSE(manager.isLoggedIn());
  EXPECT_EQ(manager.state(), LoginState::NotLoggedIn);
  EXPECT_TRUE(manager.username().isEmpty());
}

TEST(LeetCodeSessionManager, RefreshWithoutCookiesEmitsLoginNotCompleted) {
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client);
  QSignalSpy failedSpy(&manager, &LeetCodeSessionManager::loginFailed);

  manager.refreshSession();

  ASSERT_EQ(failedSpy.count(), 1);
  EXPECT_TRUE(failedSpy[0][0].toString().contains(QStringLiteral("LOGIN_NOT_COMPLETED")));
  EXPECT_FALSE(manager.isLoggedIn());
}

TEST(LeetCodeSessionManager, AuthenticatedResultTransitionsToLoggedIn) {
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client);
  manager.updateCookies({makeSessionCookie()});

  QSignalSpy stateSpy(&manager, &LeetCodeSessionManager::stateChanged);
  QSignalSpy loggedSpy(&manager, &LeetCodeSessionManager::loginStateChanged);
  QSignalSpy successSpy(&manager, &LeetCodeSessionManager::loginSucceeded);
  QSignalSpy userSpy(&manager, &LeetCodeSessionManager::userInfoChanged);

  client.nextResult.signedIn = true;
  client.nextResult.username = QStringLiteral("alice");
  manager.refreshSession();

  EXPECT_TRUE(manager.isLoggedIn());
  EXPECT_EQ(manager.state(), LoginState::LoggedIn);
  EXPECT_EQ(manager.username(), QStringLiteral("alice"));
  EXPECT_EQ(client.validateCalls, 1);
  ASSERT_EQ(client.applied.size(), 1);
  EXPECT_EQ(client.applied[0].name, QStringLiteral("LEETCODE_SESSION"));
  ASSERT_EQ(stateSpy.count(), 1);
  EXPECT_EQ(stateSpy[0][0].value<LoginState>(), LoginState::LoggedIn);
  EXPECT_EQ(loggedSpy[0][0].toBool(), true);
  EXPECT_EQ(successSpy.count(), 1);
  ASSERT_EQ(userSpy.count(), 1);
  EXPECT_EQ(userSpy[0][0].toString(), QStringLiteral("alice"));
}

TEST(LeetCodeSessionManager, UnauthenticatedResultFailsLogin) {
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client);
  manager.updateCookies({makeSessionCookie()});

  QSignalSpy failedSpy(&manager, &LeetCodeSessionManager::loginFailed);
  client.nextResult.signedIn = false;  // isSignedIn=false → AuthenticationFailed
  manager.refreshSession();

  EXPECT_FALSE(manager.isLoggedIn());
  ASSERT_EQ(failedSpy.count(), 1);
  EXPECT_TRUE(failedSpy[0][0].toString().contains(QStringLiteral("AUTHENTICATION_FAILED")));
}

TEST(LeetCodeSessionManager, SessionExpiredResultEmitsSessionExpired) {
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client);
  manager.updateCookies({makeSessionCookie()});
  client.nextResult.signedIn = true;
  manager.refreshSession();
  EXPECT_TRUE(manager.isLoggedIn());

  QSignalSpy expiredSpy(&manager, &LeetCodeSessionManager::sessionExpired);
  QSignalSpy stateSpy(&manager, &LeetCodeSessionManager::stateChanged);
  client.nextResult = AuthResult{};
  client.nextResult.errorCode = alg::err::Code::SessionExpired;
  manager.refreshSession();

  EXPECT_FALSE(manager.isLoggedIn());
  EXPECT_EQ(manager.state(), LoginState::SessionExpired);
  EXPECT_TRUE(manager.username().isEmpty());
  EXPECT_EQ(expiredSpy.count(), 1);
  ASSERT_EQ(stateSpy.count(), 1);
  EXPECT_EQ(stateSpy[0][0].value<LoginState>(), LoginState::SessionExpired);
}

TEST(LeetCodeSessionManager, NetworkErrorEmitsNetworkErrorSignal) {
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client);
  manager.updateCookies({makeSessionCookie()});

  QSignalSpy netSpy(&manager, &LeetCodeSessionManager::networkError);
  QSignalSpy stateSpy(&manager, &LeetCodeSessionManager::stateChanged);
  client.nextResult.errorCode = alg::err::Code::Network;
  manager.refreshSession();

  EXPECT_EQ(manager.state(), LoginState::NetworkError);
  ASSERT_EQ(netSpy.count(), 1);
  EXPECT_TRUE(netSpy[0][0].toString().contains(QStringLiteral("NETWORK_ERROR")));
  ASSERT_EQ(stateSpy.count(), 1);
  EXPECT_EQ(stateSpy[0][0].value<LoginState>(), LoginState::NetworkError);
}

TEST(LeetCodeSessionManager, LogoutClearsClientAndState) {
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client);
  manager.updateCookies({makeSessionCookie()});
  client.nextResult.signedIn = true;
  manager.refreshSession();
  EXPECT_TRUE(manager.isLoggedIn());

  manager.logout();

  EXPECT_TRUE(client.cleared);
  EXPECT_FALSE(manager.isLoggedIn());
  EXPECT_EQ(manager.state(), LoginState::NotLoggedIn);
  EXPECT_TRUE(manager.username().isEmpty());
}

TEST(LeetCodeSessionManager, CookieUpdateDebouncesValidation) {
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client);

  manager.updateCookies({makeSessionCookie()});
  EXPECT_EQ(client.validateCalls, 0);  // 去抖期内不立即请求
  QTest::qWait(1200);
  EXPECT_EQ(client.validateCalls, 1);  // 去抖到期后自动认证
}

TEST(LeetCodeSessionManager, WebEngineStartLoginCreatesViewAndLoadsSite) {
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client);
  QSignalSpy stateSpy(&manager, &LeetCodeSessionManager::stateChanged);

  manager.startLogin();

  EXPECT_EQ(manager.state(), LoginState::LoggingIn);
  EXPECT_NE(manager.profile(), nullptr);
  EXPECT_NE(manager.webContainer(), nullptr);
  ASSERT_EQ(stateSpy.count(), 1);
  EXPECT_EQ(stateSpy[0][0].value<LoginState>(), LoginState::LoggingIn);

  manager.logout();
  EXPECT_EQ(manager.state(), LoginState::NotLoggedIn);
}
