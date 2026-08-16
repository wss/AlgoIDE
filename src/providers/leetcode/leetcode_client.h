#pragma once

#include <QJsonObject>

#include "providers/leetcode/leetcode_api_spec.h"
#include "providers/leetcode/leetcode_cookie.h"
#include "providers/leetcode/leetcode_session_types.h"

class QNetworkAccessManager;
class QNetworkCookieJar;
class QNetworkReply;
class QTimer;

// LeetCode 认证客户端（WebEngine 登录 PoC，TDD 6.1.2）。
// 职责：持有独立 QNetworkAccessManager + Cookie Jar，向 LeetCode 发起最小的
// 认证请求（GraphQL userStatus）。不负责 UI / 登录页；endpoint 与 query 收敛在本类。
//
// 注意：WebEngine 与 QNAM 是两个网络环境，SessionManager 必须显式注入 Cookie
// （applyCookies），本类不假设两者自动共享。

namespace alg::lc {

class LeetCodeClient : public QObject {
  Q_OBJECT

 public:
  explicit LeetCodeClient(QObject* parent = nullptr);

  void setSite(Site site) { site_ = site; }
  Site site() const { return site_; }

  // 覆盖式注入 Cookie（调用方已按目标站点筛选），写入 QNetworkCookieJar。
  virtual void applyCookies(const QList<LeetCodeCookie>& cookies);
  // 发起 userStatus；登录成功后再拉公开资料补昵称/头像。结果经 validationFinished 返回。
  virtual void validateSession();
  virtual void clearSession();

  QList<LeetCodeCookie> cookies() const { return cookies_; }

 signals:
  void validationFinished(const alg::lc::AuthResult& result);

 private:
  void onReplyFinished(QNetworkReply* reply);
  void onTimeout();
  void postGraphql(const char* operationName, const char* query, const QJsonObject& variables);
  void emitAuth(const AuthResult& result);
  void requestPublicProfile(const QString& slug);

  QNetworkAccessManager* nam_ = nullptr;
  QNetworkCookieJar* cookieJar_ = nullptr;
  QNetworkReply* reply_ = nullptr;
  QTimer* timeoutTimer_ = nullptr;
  QList<LeetCodeCookie> cookies_;
  Site site_ = Site::Cn;
  bool timedOut_ = false;
  bool suppressResult_ = false;
  bool awaitingProfile_ = false;
  AuthResult pendingAuth_;
};

}  // namespace alg::lc
