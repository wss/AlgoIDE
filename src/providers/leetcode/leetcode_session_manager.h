#pragma once

#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>

#include "providers/leetcode/leetcode_api_spec.h"
#include "providers/leetcode/leetcode_cookie.h"
#include "providers/leetcode/leetcode_session_types.h"

class QNetworkCookie;
class QTimer;
class QWidget;
class QWebEngineCookieStore;
class QWebEngineProfile;
class QWebEngineView;

// WebEngine 登录会话管理器（WebEngine 登录 PoC，TDD 6.1.2）。
//
// 职责边界：
// - 拥有 QWebEngineProfile（应用生命周期内保持，防止 Cookie 随 Profile 销毁失效）；
// - 监听 QWebEngineCookieStore 的 cookieAdded / cookieRemoved，维护 QList<LeetCodeCookie>；
// - 登录态判定 = 存在适用于站点的 Cookie + LeetCodeClient 认证请求成功；
// - 不负责题目 API，不直接读写其他浏览器 Cookie，不保存密码。

namespace alg::lc {

class LeetCodeClient;

class LeetCodeSessionManager : public QObject {
  Q_OBJECT

 public:
  explicit LeetCodeSessionManager(LeetCodeClient* client, QObject* parent = nullptr);
  ~LeetCodeSessionManager() override;

  bool isLoggedIn() const { return state_ == LoginState::LoggedIn; }
  LoginState state() const { return state_; }
  QString username() const { return username_; }
  Site site() const { return site_; }

  // WebEngine 视图容器（QWidget），供 LoginWidget 嵌入；生命周期归本管理器。
  // 首次调用会惰性创建 Profile/View（允许 Application 启动时直接挂载）。
  QWidget* webContainer();
  QWebEngineProfile* profile() const { return profile_; }

  void setSite(Site site) { site_ = site; }

  // 打开/复用 WebEngine 并加载 LeetCode 站点，进入 LoggingIn。
  void startLogin();
  // 清 WebEngine Profile Cookie + 内存列表 + QNAM Jar，回到 NotLoggedIn。
  void logout();
  // 用当前 Cookie 重新执行认证请求。
  void refreshSession();

  // 覆盖式更新 Cookie 列表（CookieStore 事件与未来持久化恢复共用），触发去抖校验。
  void updateCookies(const QList<LeetCodeCookie>& cookies);
  QList<LeetCodeCookie> cookies() const { return cookies_; }

 signals:
  void loginStateChanged(bool loggedIn);
  void stateChanged(alg::lc::LoginState state);
  void loginSucceeded();
  void loginFailed(QString reason);
  void sessionExpired();
  void networkError(QString reason);
  void userInfoChanged(const QString& username);

 private:
  QWebEngineProfile* ensureWebEngine();
  QUrl siteUrl() const;
  void onCookieAdded(const QNetworkCookie& cookie);
  void onCookieRemoved(const QNetworkCookie& cookie);
  void scheduleValidation();
  void runValidation();
  void onValidationFinished(const AuthResult& result);
  void expireSession();
  void setState(LoginState state);
  void updateClientCookies();

  LeetCodeClient* client_ = nullptr;
  QWebEngineProfile* profile_ = nullptr;
  QPointer<QWebEngineView> view_;
  QPointer<QWidget> container_;
  QTimer* debounceTimer_ = nullptr;
  QList<LeetCodeCookie> cookies_;
  LoginState state_ = LoginState::NotLoggedIn;
  QString username_;
  Site site_ = Site::Cn;
  bool validationInFlight_ = false;
};

}  // namespace alg::lc
