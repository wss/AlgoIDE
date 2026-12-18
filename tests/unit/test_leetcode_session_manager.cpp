#include <gtest/gtest.h>

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineView>

#include "infra/secure_storage.h"
#include "infra/sqlite_store.h"
#include "providers/leetcode/leetcode_client.h"
#include "providers/leetcode/leetcode_cookie.h"
#include "providers/leetcode/leetcode_session_manager.h"
#include "providers/leetcode/leetcode_session_store.h"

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

// 启用持久化的测试环境：真实 SqliteStore（临时目录）+ 真实 SecureStorage（DPAPI）
struct StoreEnv {
  QTemporaryDir dir;
  alg::SqliteStore store;
  alg::SecureStorage storage;

  StoreEnv() { EXPECT_TRUE(store.open(dir.filePath(QStringLiteral("sess.db")))); }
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
  QSignalSpy userSpy(&manager,
                     &LeetCodeSessionManager::userInfoChanged);  // displayName, avatarUrl, userSlug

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

TEST(LeetCodeSessionManager, MissingBrowserPluginFailsClearly) {
  QTemporaryDir dir;
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client);
  manager.setBrowserPluginPath(dir.filePath(QStringLiteral("missing-login-plugin.dll")));
  QSignalSpy failedSpy(&manager, &LeetCodeSessionManager::loginFailed);

  manager.startLogin();

  EXPECT_FALSE(manager.browserActive());
  EXPECT_EQ(manager.state(), LoginState::NotLoggedIn);
  ASSERT_EQ(failedSpy.count(), 1);
  EXPECT_TRUE(failedSpy[0][0].toString().contains(QStringLiteral("LOGIN_MODULE_UNAVAILABLE")));
}

TEST(LeetCodeSessionManager, WebEngineStartLoginCreatesViewAndLoadsSite) {
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client);
  QSignalSpy stateSpy(&manager, &LeetCodeSessionManager::stateChanged);

  manager.startLogin();

  EXPECT_EQ(manager.state(), LoginState::LoggingIn);
  EXPECT_TRUE(manager.browserActive());
  ASSERT_NE(manager.webContainer(), nullptr);
  // 插件仍必须绑定自定义 OffTheRecord Profile，避免 Cookie 写入默认持久存储。
  auto* view = manager.webContainer()->findChild<QWebEngineView*>();
  ASSERT_NE(view, nullptr);
  EXPECT_EQ(view->page()->profile()->persistentCookiesPolicy(),
            QWebEngineProfile::NoPersistentCookies);
  ASSERT_EQ(stateSpy.count(), 1);
  EXPECT_EQ(stateSpy[0][0].value<LoginState>(), LoginState::LoggingIn);

  manager.logout();
  EXPECT_EQ(manager.state(), LoginState::NotLoggedIn);
}

// ===== WebEngine 按需创建与销毁（登录内存优化，TDD 6.1.2） =====

TEST(LeetCodeSessionManager, WebEngineNotCreatedUntilStartLogin) {
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client);
  EXPECT_FALSE(manager.browserActive());  // 构造和 restore 均不加载登录浏览器插件。
  manager.startLogin();
  EXPECT_TRUE(manager.browserActive());
}

TEST(LeetCodeSessionManager, LogoutTearsDownWebEngineAndStartLoginRecreates) {
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client);
  manager.startLogin();
  ASSERT_TRUE(manager.browserActive());

  manager.logout();
  EXPECT_FALSE(manager.browserActive());  // 销毁浏览器对象，插件 DLL 保持加载。

  manager.startLogin();
  ASSERT_TRUE(manager.browserActive());
  auto* view = manager.webContainer()->findChild<QWebEngineView*>();
  ASSERT_NE(view, nullptr);
  EXPECT_EQ(view->page()->profile()->persistentCookiesPolicy(),
            QWebEngineProfile::NoPersistentCookies);
}

TEST(LeetCodeSessionManager, LoginSuccessTearsDownWebEngineButKeepsSession) {
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client);
  manager.startLogin();
  ASSERT_TRUE(manager.browserActive());

  manager.updateCookies({makeSessionCookie()});
  client.nextResult.signedIn = true;
  client.nextResult.username = QStringLiteral("alice");
  manager.refreshSession();

  ASSERT_TRUE(manager.isLoggedIn());
  EXPECT_FALSE(manager.browserActive());   // 登录成功即销毁浏览器对象。
  EXPECT_EQ(manager.cookies().size(), 1);  // 会话 Cookie 留在内存，后续 API 注入不受影响
  EXPECT_EQ(client.applied.size(), 1);     // QNAM Jar 已注入同一会话
}

// ===== Phase 8 持久化与启动恢复（AC-02 重启自动恢复） =====

TEST(LeetCodeSessionManager, LoginPersistsCookiesToStore) {
  StoreEnv env;
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client, &env.storage, &env.store);
  manager.updateCookies({makeSessionCookie()});
  client.nextResult.signedIn = true;
  client.nextResult.username = QStringLiteral("alice");

  manager.refreshSession();

  EXPECT_TRUE(manager.isLoggedIn());
  const QList<LeetCodeCookie> persisted = LeetCodeSessionStore(&env.storage, &env.store).load();
  ASSERT_EQ(persisted.size(), 1);
  EXPECT_EQ(persisted[0].name, QStringLiteral("LEETCODE_SESSION"));
}

TEST(LeetCodeSessionManager, RestoreLoadsCookiesAndValidatesAsync) {
  StoreEnv env;
  LeetCodeSessionStore sessionStore(&env.storage, &env.store);
  ASSERT_TRUE(sessionStore.save({makeSessionCookie()}));

  FakeAuthClient client;
  LeetCodeSessionManager manager(&client, &env.storage, &env.store);
  client.nextResult.signedIn = true;
  client.nextResult.username = QStringLiteral("alice");

  manager.restore();
  EXPECT_EQ(manager.cookies().size(), 1);  // 内存立即恢复
  EXPECT_TRUE(manager.isRestoring());
  EXPECT_EQ(client.validateCalls, 0);  // 去抖期内不立即请求
  QTest::qWait(1200);                  // 去抖到期自动认证

  EXPECT_EQ(client.validateCalls, 1);
  EXPECT_TRUE(manager.isLoggedIn());
  EXPECT_EQ(manager.username(), QStringLiteral("alice"));
  EXPECT_FALSE(manager.isRestoring());
}

TEST(LeetCodeSessionManager, RestoreExpiredSessionClearsEverything) {
  StoreEnv env;
  LeetCodeSessionStore sessionStore(&env.storage, &env.store);
  ASSERT_TRUE(sessionStore.save({makeSessionCookie()}));

  FakeAuthClient client;
  LeetCodeSessionManager manager(&client, &env.storage, &env.store);
  QSignalSpy expiredSpy(&manager, &LeetCodeSessionManager::sessionExpired);
  client.nextResult.errorCode = alg::err::Code::SessionExpired;

  manager.restore();
  QTest::qWait(1200);

  EXPECT_EQ(manager.state(), LoginState::SessionExpired);
  EXPECT_FALSE(manager.isLoggedIn());
  EXPECT_TRUE(manager.cookies().isEmpty());
  EXPECT_TRUE(client.cleared);
  EXPECT_TRUE(sessionStore.load().isEmpty());  // 加密存储同步清除
  EXPECT_EQ(expiredSpy.count(), 1);
  EXPECT_FALSE(manager.isRestoring());
}

TEST(LeetCodeSessionManager, RestoreWithNetworkErrorKeepsLocalState) {
  StoreEnv env;
  LeetCodeSessionStore sessionStore(&env.storage, &env.store);
  ASSERT_TRUE(sessionStore.save({makeSessionCookie()}));

  FakeAuthClient client;
  LeetCodeSessionManager manager(&client, &env.storage, &env.store);
  QSignalSpy expiredSpy(&manager, &LeetCodeSessionManager::sessionExpired);
  QSignalSpy netSpy(&manager, &LeetCodeSessionManager::networkError);
  client.nextResult.errorCode = alg::err::Code::Network;

  manager.restore();
  QTest::qWait(1200);

  EXPECT_EQ(manager.state(), LoginState::NotLoggedIn);  // 保留本地状态，不置失效
  EXPECT_EQ(manager.cookies().size(), 1);               // 内存 Cookie 保留
  EXPECT_EQ(sessionStore.load().size(), 1);             // 加密存储保留
  EXPECT_EQ(expiredSpy.count(), 0);
  EXPECT_EQ(netSpy.count(), 0);
  EXPECT_FALSE(manager.isRestoring());
}

TEST(LeetCodeSessionManager, HandleSessionExpiredClearsAllAndEmits) {
  StoreEnv env;
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client, &env.storage, &env.store);
  manager.updateCookies({makeSessionCookie()});
  client.nextResult.signedIn = true;
  manager.refreshSession();
  EXPECT_TRUE(manager.isLoggedIn());
  EXPECT_EQ(LeetCodeSessionStore(&env.storage, &env.store).load().size(), 1);

  // NetworkClient 401/403 探测 → handleSessionExpired：全清（内存/Jar/WebEngine/存储）
  QSignalSpy expiredSpy(&manager, &LeetCodeSessionManager::sessionExpired);
  manager.handleSessionExpired();

  EXPECT_EQ(manager.state(), LoginState::SessionExpired);
  EXPECT_TRUE(manager.cookies().isEmpty());
  EXPECT_TRUE(client.cleared);
  EXPECT_TRUE(LeetCodeSessionStore(&env.storage, &env.store).load().isEmpty());
  EXPECT_EQ(expiredSpy.count(), 1);
}

TEST(LeetCodeSessionManager, LogoutClearsPersistedSession) {
  StoreEnv env;
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client, &env.storage, &env.store);
  manager.updateCookies({makeSessionCookie()});
  client.nextResult.signedIn = true;
  manager.refreshSession();
  EXPECT_TRUE(manager.isLoggedIn());

  manager.logout();

  EXPECT_EQ(manager.state(), LoginState::NotLoggedIn);
  EXPECT_TRUE(LeetCodeSessionStore(&env.storage, &env.store).load().isEmpty());
}

TEST(LeetCodeSessionManager, PersistFailureEmitsCookieError) {
  // 持久化启用但写库失败（未打开的 SqliteStore）→ COOKIE_ERROR 分类可测
  QTemporaryDir dir;
  alg::SqliteStore closedStore;  // 不 open
  alg::SecureStorage storage;
  FakeAuthClient client;
  LeetCodeSessionManager manager(&client, &storage, &closedStore);
  manager.updateCookies({makeSessionCookie()});

  QSignalSpy failedSpy(&manager, &LeetCodeSessionManager::loginFailed);
  client.nextResult.signedIn = true;
  client.nextResult.username = QStringLiteral("alice");
  manager.refreshSession();

  EXPECT_TRUE(manager.isLoggedIn());  // 本次会话仍有效（仅持久化失败）
  ASSERT_EQ(failedSpy.count(), 1);
  EXPECT_TRUE(failedSpy[0][0].toString().contains(QStringLiteral("COOKIE_ERROR")));
}
