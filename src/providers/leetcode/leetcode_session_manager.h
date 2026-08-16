#pragma once

#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>

#include "providers/leetcode/leetcode_api_spec.h"
#include "providers/leetcode/leetcode_cookie.h"
#include "providers/leetcode/leetcode_session_store.h"
#include "providers/leetcode/leetcode_session_types.h"

class QNetworkCookie;
class QTimer;
class QWidget;
class QWebEngineCookieStore;
class QWebEngineProfile;
class QWebEngineView;

namespace alg {

class SecureStorage;
class SqliteStore;

namespace lc {

class LeetCodeClient;

// WebEngine 登录会话管理器（TDD 6.1，唯一主通道）。
//
// 职责边界：
// - 按需（惰性）创建 QWebEngineProfile：启动 restore 校验走 QNAM，无需登录页时不创建
//   WebEngine，避免渲染进程常驻占内存（TDD 6.1.2 优化）；
// - 登录成功 / 登出 / 会话失效即整体销毁 WebEngine（Cookie 已同步到内存列表与
//   QNAM Jar，销毁不影响后续 API 会话），下次登录重建全新 Profile；
// - 监听 QWebEngineCookieStore 的 cookieAdded / cookieRemoved，维护 QList<LeetCodeCookie>；
// - 登录态判定 = 存在适用于站点的 Cookie + LeetCodeClient 认证请求成功；
// - 会话持久化（Phase 8）：登录成功经 LeetCodeSessionStore（DPAPI 加密）落库，
//   启动时 restore() 恢复并异步 userStatus 校验（AC-02 重启自动恢复）；
// - 401/403（NetworkClient 探测）→ handleSessionExpired() 全清并广播 sessionExpired；
// - 不负责题目 API，不直接读写其他浏览器 Cookie，不保存密码。

class LeetCodeSessionManager : public QObject {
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

  // WebEngine 视图容器（QWidget），供 LoginWidget 嵌入；生命周期归本管理器。
  // 首次调用会惰性创建 Profile/View（允许 Application 启动时直接挂载）。
  QWidget* webContainer();
  QWebEngineProfile* profile() const { return profile_; }

  void setSite(Site site) { site_ = site; }

  // 打开/复用 WebEngine 并加载 LeetCode 站点，进入 LoggingIn（首次调用惰性创建 WebEngine）。
  void startLogin();
  // 清 WebEngine Profile Cookie + 内存列表 + QNAM Jar + 加密存储，回到 NotLoggedIn。
  void logout();
  // 用当前 Cookie 重新执行认证请求。
  void refreshSession();

  // 启动恢复：从加密存储加载 Cookie 并异步 userStatus 校验（去抖后自动执行）。
  // 有效 → LoggedIn 回填用户名；失效/未认证 → 全清 + SessionExpired；
  // 网络不可达 → 保留本地状态（不清存储、不提示）。
  void restore();
  // NetworkClient 401/403 探测入口：全清并广播 sessionExpired。
  void handleSessionExpired();

  // 覆盖式更新 Cookie 列表（CookieStore 事件与持久化恢复共用），触发去抖校验。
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
  // 审计 C#9：启动恢复时网络不可达（本地会话保留、未通过在线校验），
  // 携带上次落库用户名供组合根显示「账号 · {user}（离线）」；空串 = 无记录。
  void restoredOffline(const QString& username);

 private:
  QWebEngineProfile* ensureWebEngine();
  void teardownWebEngine();
  QUrl siteUrl() const;
  void onCookieAdded(const QNetworkCookie& cookie);
  void onCookieRemoved(const QNetworkCookie& cookie);
  void scheduleValidation();
  void runValidation();
  void onValidationFinished(const AuthResult& result);
  void expireSession();
  void persist();
  void setState(LoginState state);
  void updateClientCookies();

  LeetCodeClient* client_ = nullptr;
  LeetCodeSessionStore store_;
  QWebEngineProfile* profile_ = nullptr;
  QPointer<QWebEngineView> view_;
  QPointer<QWidget> container_;
  QTimer* debounceTimer_ = nullptr;
  QList<LeetCodeCookie> cookies_;
  LoginState state_ = LoginState::NotLoggedIn;
  QString username_;
  QString userSlug_;
  QString avatarUrl_;
  Site site_ = Site::Cn;
  bool validationInFlight_ = false;
  bool restoring_ = false;  // 启动恢复校验进行中（sessionExpired 时用于区分来源）
};

}  // namespace lc
}  // namespace alg
