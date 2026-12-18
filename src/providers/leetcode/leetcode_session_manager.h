#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include "providers/leetcode/leetcode_api_spec.h"
#include "providers/leetcode/leetcode_cookie.h"
#include "providers/leetcode/leetcode_session_store.h"
#include "providers/leetcode/leetcode_session_types.h"
#include "providers/leetcode/login_browser.h"

class QPluginLoader;
class QTimer;
class QUrl;
class QWidget;

namespace alg {

class SecureStorage;
class SqliteStore;

namespace lc {

class LeetCodeClient;

// 登录会话状态机（TDD 6.1，WebEngine 内嵌登录为唯一主通道）。
// 主程序只维护 Cookie、认证和 DPAPI 持久化；WebEngine 视图/Profile/CookieStore
// 由 plugins/login 中的 LoginBrowser 插件按需加载，避免冷启动载入浏览器 DLL。
class LeetCodeSessionManager : public QObject, private LoginBrowserSink {
  Q_OBJECT

 public:
  // storage/store 缺省为 nullptr：持久化未启用（测试或纯内存场景）。
  explicit LeetCodeSessionManager(LeetCodeClient* client, SecureStorage* storage = nullptr,
                                  SqliteStore* store = nullptr, QObject* parent = nullptr);
  ~LeetCodeSessionManager() override;

  bool isLoggedIn() const { return state_ == LoginState::LoggedIn; }
  LoginState state() const { return state_; }
  QString username() const { return username_; }
  QString userSlug() const { return userSlug_; }
  QString avatarUrl() const { return avatarUrl_; }
  Site site() const { return site_; }
  bool isRestoring() const { return restoring_; }

  // 首次调用经 Qt 插件加载浏览器并返回容器；加载失败返回 nullptr。
  QWidget* webContainer();
  bool browserActive() const { return browser_ != nullptr; }
  // 仅允许在首次加载前设置，供安装诊断与缺失插件回归测试使用。
  void setBrowserPluginPath(const QString& path) { browserPluginPath_ = path; }

  void setSite(Site site) { site_ = site; }

  void startLogin();
  void logout();
  void refreshSession();
  void restore();
  void handleSessionExpired();

  void updateCookies(const QList<LeetCodeCookie>& cookies);
  QList<LeetCodeCookie> cookies() const { return cookies_; }

 signals:
  void loginStateChanged(bool loggedIn);
  void stateChanged(alg::lc::LoginState state);
  void loginSucceeded();
  void loginFailed(QString reason);
  void sessionExpired();
  void networkError(QString reason);
  void userInfoChanged(const QString& username, const QString& avatarUrl, const QString& userSlug);
  void restoredOffline(const QString& username);

 private:
  bool ensureWebEngine();
  void teardownWebEngine();
  QUrl siteUrl() const;
  void onCookieAdded(const LeetCodeCookie& cookie) override;
  void onCookieRemoved(const LeetCodeCookie& cookie) override;
  void scheduleValidation();
  void runValidation();
  void onValidationFinished(const AuthResult& result);
  void expireSession();
  void persist();
  void setState(LoginState state);
  void updateClientCookies();

  LeetCodeClient* client_ = nullptr;
  LeetCodeSessionStore store_;
  QPluginLoader* browserLoader_ = nullptr;
  LoginBrowser* browser_ = nullptr;
  QString browserPluginPath_;
  QTimer* debounceTimer_ = nullptr;
  QList<LeetCodeCookie> cookies_;
  LoginState state_ = LoginState::NotLoggedIn;
  QString username_;
  QString userSlug_;
  QString avatarUrl_;
  Site site_ = Site::Cn;
  bool validationInFlight_ = false;
  bool restoring_ = false;
};

}  // namespace lc
}  // namespace alg
