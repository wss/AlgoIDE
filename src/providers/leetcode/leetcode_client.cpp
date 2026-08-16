#include "providers/leetcode/leetcode_client.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkCookie>
#include <QNetworkCookieJar>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>

#include "infra/log_service.h"
#include "providers/leetcode/leetcode_api_spec.h"
#include "providers/leetcode/leetcode_cookie.h"
#include "providers/leetcode/leetcode_dto.h"

namespace alg::lc {

namespace {

// QNetworkCookieJar::setAllCookies 为 protected，经公开子类暴露“整体替换”。
class LeetCodeCookieJar : public QNetworkCookieJar {
 public:
  using QNetworkCookieJar::QNetworkCookieJar;
  void replaceAll(const QList<QNetworkCookie>& cookies) { setAllCookies(cookies); }
};

const char* kUserAgent =
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/124.0.0.0 Safari/537.36";
constexpr int kTimeoutMs = 20000;

QString errorName(err::Code code) {
  switch (code) {
    case err::Code::LoginNotCompleted:
      return QStringLiteral("LOGIN_NOT_COMPLETED");
    case err::Code::AuthenticationFailed:
      return QStringLiteral("AUTHENTICATION_FAILED");
    case err::Code::SessionExpired:
      return QStringLiteral("SESSION_EXPIRED");
    case err::Code::Network:
      return QStringLiteral("NETWORK_ERROR");
    case err::Code::LeetCodeUnavailable:
      return QStringLiteral("LEETCODE_UNAVAILABLE");
    case err::Code::InvalidResponse:
      return QStringLiteral("INVALID_RESPONSE");
    case err::Code::CookieError:
      return QStringLiteral("COOKIE_ERROR");
    default:
      return QStringLiteral("OK");
  }
}

}  // namespace

LeetCodeClient::LeetCodeClient(QObject* parent) : QObject(parent) {
  nam_ = new QNetworkAccessManager(this);
  cookieJar_ = new LeetCodeCookieJar(this);
  nam_->setCookieJar(cookieJar_);
  timeoutTimer_ = new QTimer(this);
  timeoutTimer_->setSingleShot(true);
  timeoutTimer_->setInterval(kTimeoutMs);
  connect(timeoutTimer_, &QTimer::timeout, this, &LeetCodeClient::onTimeout);
}

void LeetCodeClient::applyCookies(const QList<LeetCodeCookie>& cookies) {
  cookies_ = cookies;
  QList<QNetworkCookie> netCookies;
  netCookies.reserve(cookies_.size());
  for (const LeetCodeCookie& cookie : cookies_) {
    if (cookie.name.isEmpty()) continue;
    netCookies.append(cookie.toNetworkCookie());
  }
  if (cookieJar_) static_cast<LeetCodeCookieJar*>(cookieJar_)->replaceAll(netCookies);
  LOG_DEBUG("[LeetCode] cookie jar updated: {} cookies", netCookies.size());
}

void LeetCodeClient::clearSession() {
  cookies_.clear();
  awaitingProfile_ = false;
  pendingAuth_ = {};
  if (cookieJar_) static_cast<LeetCodeCookieJar*>(cookieJar_)->replaceAll({});
  if (reply_) {
    suppressResult_ = true;
    reply_->abort();
    reply_ = nullptr;
  }
  timeoutTimer_->stop();
  LOG_INFO("[LeetCode] client session cleared");
}

void LeetCodeClient::postGraphql(const char* operationName, const char* query,
                                 const QJsonObject& variables) {
  const QUrl url(graphqlEndpoint(site_));
  QNetworkRequest request(url);
  request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
  request.setRawHeader("User-Agent", kUserAgent);
  const QByteArray origin = siteBaseUrl(site_).toUtf8();
  request.setRawHeader("Origin", origin);
  request.setRawHeader("Referer", origin + "/");

  QJsonObject body;
  body.insert(QStringLiteral("operationName"), QString::fromUtf8(operationName));
  body.insert(QStringLiteral("query"), QString::fromUtf8(query));
  body.insert(QStringLiteral("variables"), variables);

  timedOut_ = false;
  QNetworkReply* reply = nam_->post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
  reply_ = reply;
  connect(reply, &QNetworkReply::finished, this, [this, reply]() { onReplyFinished(reply); });
  timeoutTimer_->start();
}

void LeetCodeClient::emitAuth(const AuthResult& result) {
  awaitingProfile_ = false;
  if (result.errorCode == err::Code::Ok) {
    LOG_INFO("[LeetCode] Authentication succeeded (displayName={}, slug={})",
             result.username.toStdString(), result.userSlug.toStdString());
  } else {
    LOG_WARN("[LeetCode] Authentication failed: {} (http {})",
             errorName(result.errorCode).toStdString(), result.httpStatus);
  }
  emit validationFinished(result);
}

void LeetCodeClient::requestPublicProfile(const QString& slug) {
  awaitingProfile_ = true;
  const char* query =
      site_ == Site::Com ? kUserPublicProfileQueryCom : kUserPublicProfileQueryCn;
  const QJsonObject variables = site_ == Site::Com ? QJsonObject{{"username", slug}}
                                                   : QJsonObject{{"userSlug", slug}};
  postGraphql(kOpUserPublicProfile, query, variables);
}

void LeetCodeClient::validateSession() {
  if (reply_) return;  // 已有请求在飞
  const QUrl url(graphqlEndpoint(site_));
  if (cookiesForUrl(cookies_, url).isEmpty()) {
    AuthResult result;
    result.errorCode = err::Code::LoginNotCompleted;
    emit validationFinished(result);
    return;
  }
  awaitingProfile_ = false;
  pendingAuth_ = {};
  postGraphql(kOpUserStatus, kUserStatusQuery, {});
}

void LeetCodeClient::onReplyFinished(QNetworkReply* reply) {
  if (reply_ == reply) {
    reply_ = nullptr;
    timeoutTimer_->stop();
  }
  if (!reply) return;
  const bool suppress = suppressResult_;
  suppressResult_ = false;

  const QNetworkReply::NetworkError netError = reply->error();
  const QString netErrorText = reply->errorString();
  const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
  const QByteArray body = reply->readAll();
  reply->deleteLater();

  if (suppress) return;

  if (awaitingProfile_) {
    if (netError == QNetworkReply::NoError && httpStatus == 200) {
      QJsonParseError parseError;
      const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
      if (parseError.error == QJsonParseError::NoError && doc.isObject()) {
        const UserPublicProfileDto profile = parseUserPublicProfile(graphqlData(doc.object()));
        if (!profile.realName.trimmed().isEmpty())
          pendingAuth_.username = profile.realName.trimmed();
        if (!profile.avatar.isEmpty()) pendingAuth_.avatarUrl = profile.avatar;
        if (!profile.userSlug.isEmpty()) pendingAuth_.userSlug = profile.userSlug;
      }
    } else {
      LOG_WARN("[LeetCode] public profile skipped: {} (http {})", netErrorText.toStdString(),
               httpStatus);
    }
    emitAuth(pendingAuth_);
    return;
  }

  AuthResult result;
  result.httpStatus = httpStatus;

  if (timedOut_) {
    result.errorCode = err::Code::Network;
    LOG_WARN("[LeetCode] Authentication failed: timeout after {} ms", kTimeoutMs);
    emitAuth(result);
    return;
  }

  if (netError != QNetworkReply::NoError) {
    if (httpStatus == 401 || httpStatus == 403) {
      result.errorCode = err::Code::SessionExpired;
    } else {
      result.errorCode = err::Code::Network;
    }
    LOG_WARN("[LeetCode] Authentication failed: {} (http {})", netErrorText.toStdString(),
             httpStatus);
    emitAuth(result);
    return;
  }

  if (httpStatus == 401 || httpStatus == 403) {
    result.errorCode = err::Code::SessionExpired;
  } else if (httpStatus != 200) {
    result.errorCode = err::Code::LeetCodeUnavailable;
  } else {
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
    const QJsonObject status = doc.object()
                                   .value(QStringLiteral("data"))
                                   .toObject()
                                   .value(QStringLiteral("userStatus"))
                                   .toObject();
    if (parseError.error != QJsonParseError::NoError || doc.isNull() || !doc.isObject() ||
        status.isEmpty()) {
      result.errorCode = err::Code::InvalidResponse;
    } else {
      const UserStatusDto dto = parseUserStatus(graphqlData(doc.object()));
      result.signedIn = dto.isSignedIn;
      result.username = dto.displayName();
      result.userSlug = dto.userSlug.isEmpty() ? dto.username : dto.userSlug;
      result.avatarUrl = dto.avatar;
      if (!result.signedIn) result.errorCode = err::Code::AuthenticationFailed;
    }
  }

  if (result.errorCode == err::Code::Ok && result.signedIn && !result.userSlug.isEmpty()) {
    pendingAuth_ = result;
    requestPublicProfile(result.userSlug);
    return;
  }
  emitAuth(result);
}

void LeetCodeClient::onTimeout() {
  if (!reply_) return;
  timedOut_ = true;
  reply_->abort();
}

}  // namespace alg::lc
