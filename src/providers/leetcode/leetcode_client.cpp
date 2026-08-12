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
#include "providers/leetcode/leetcode_cookie.h"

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
const char* kUserStatusQuery = "query userStatus { userStatus { isSignedIn username } }";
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
  if (cookieJar_) static_cast<LeetCodeCookieJar*>(cookieJar_)->replaceAll({});
  if (reply_) {
    suppressResult_ = true;
    reply_->abort();
    reply_ = nullptr;
  }
  timeoutTimer_->stop();
  LOG_INFO("[LeetCode] client session cleared");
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

  QNetworkRequest request(url);
  request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
  request.setRawHeader("User-Agent", kUserAgent);
  const QByteArray origin = siteBaseUrl(site_).toUtf8();
  request.setRawHeader("Origin", origin);
  request.setRawHeader("Referer", origin + "/");

  QJsonObject body;
  body.insert(QStringLiteral("operationName"), QStringLiteral("userStatus"));
  body.insert(QStringLiteral("query"), QString::fromUtf8(kUserStatusQuery));
  body.insert(QStringLiteral("variables"), QJsonObject());

  timedOut_ = false;
  QNetworkReply* reply = nam_->post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
  reply_ = reply;
  connect(reply, &QNetworkReply::finished, this, [this, reply]() { onReplyFinished(reply); });
  timeoutTimer_->start();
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

  if (suppress) return;  // 会话已清除，丢弃迟到结果

  AuthResult result;
  result.httpStatus = httpStatus;

  if (timedOut_) {
    result.errorCode = err::Code::Network;
    LOG_WARN("[LeetCode] Authentication failed: timeout after {} ms", kTimeoutMs);
    emit validationFinished(result);
    return;
  }

  if (netError != QNetworkReply::NoError) {
    if (httpStatus == 401) {
      result.errorCode = err::Code::SessionExpired;
    } else if (httpStatus == 403) {
      result.errorCode = err::Code::AuthenticationFailed;
    } else {
      result.errorCode = err::Code::Network;
    }
    LOG_WARN("[LeetCode] Authentication failed: {} (http {})", netErrorText.toStdString(),
             httpStatus);
    emit validationFinished(result);
    return;
  }

  if (httpStatus == 401) {
    result.errorCode = err::Code::SessionExpired;
  } else if (httpStatus == 403) {
    result.errorCode = err::Code::AuthenticationFailed;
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
      result.signedIn = status.value(QStringLiteral("isSignedIn")).toBool(false);
      result.username = status.value(QStringLiteral("username")).toString();
      if (!result.signedIn) result.errorCode = err::Code::AuthenticationFailed;
    }
  }

  if (result.errorCode == err::Code::Ok) {
    LOG_INFO("[LeetCode] Authentication succeeded");
  } else {
    LOG_WARN("[LeetCode] Authentication failed: {} (http {})",
             errorName(result.errorCode).toStdString(), httpStatus);
  }
  emit validationFinished(result);
}

void LeetCodeClient::onTimeout() {
  if (!reply_) return;
  timedOut_ = true;
  reply_->abort();
}

}  // namespace alg::lc
