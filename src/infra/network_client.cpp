#include "infra/network_client.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>

#include <atomic>
#include <memory>

#include <QPromise>
#include <QtConcurrent/QtConcurrent>

#include "infra/log_service.h"

namespace alg {

namespace {
const char* kUserAgent =
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/124.0.0.0 Safari/537.36";

err::Code classifyError(int httpStatus, QNetworkReply::NetworkError netError) {
  // 状态码优先：QNAM 对 401/403 也会置 NetworkError（AuthenticationRequiredError 等），
  // 但语义上是会话失效。
  if (httpStatus == 401 || httpStatus == 403) return err::Code::SessionExpired;
  if (httpStatus >= 400) return err::Code::Network;
  if (netError != QNetworkReply::NoError) return err::Code::Network;
  return err::Code::Ok;
}
}  // namespace

NetworkClient::NetworkClient(QObject* parent) : QObject(parent) {
  nam_ = new QNetworkAccessManager(this);
}

NetworkClient::~NetworkClient() = default;

void NetworkClient::setCookieProvider(std::function<QByteArray(const QUrl&)> provider) {
  cookieProvider_ = std::move(provider);
}

void NetworkClient::setCsrfTokenProvider(std::function<QByteArray(const QUrl&)> provider) {
  csrfTokenProvider_ = std::move(provider);
}

void NetworkClient::configureRequest(QNetworkRequest& req, bool isPost) const {
  req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
  req.setRawHeader("User-Agent", kUserAgent);
  // 浏览器级请求头（TDD 6.2.1：Cloudflare 风控要求完整头，probe 已示范）：
  // Origin = scheme://host，Referer = 请求 URL。仅 POST 附加（与 probe 已验证路径一致）。
  if (isPost) {
    const QUrl url = req.url();
    req.setRawHeader("Origin", url.scheme().toUtf8() + "://" + url.host().toUtf8());
    req.setRawHeader("Referer", url.toEncoded());
  }
  if (cookieProvider_) {
    const QByteArray cookie = cookieProvider_(req.url());
    if (!cookie.isEmpty()) req.setRawHeader("Cookie", cookie);
  }
  if (isPost && csrfTokenProvider_) {
    const QByteArray csrf = csrfTokenProvider_(req.url());
    if (!csrf.isEmpty()) req.setRawHeader("x-csrftoken", csrf);
  }
}

QFuture<HttpResponse> NetworkClient::get(const QString& url, int timeoutMs) {
  return send(url, {}, /*isPost=*/false, timeoutMs);
}

QFuture<HttpResponse> NetworkClient::postJson(const QString& url, const QJsonDocument& body,
                                              int timeoutMs) {
  return send(url, body, /*isPost=*/true, timeoutMs);
}

QFuture<HttpResponse> NetworkClient::send(const QString& url, const QJsonDocument& jsonBody,
                                          bool isPost, int timeoutMs) {
  // QPromise 与 QFuture 同为引用计数对象，可安全拷贝进多个 lambda；
  // 用 shared state + std::once_flag 保证恰好结算一次。
  auto promise = std::make_shared<QPromise<HttpResponse>>();
  QFuture<HttpResponse> future = promise->future();
  auto once = std::make_shared<std::once_flag>();
  auto done = std::make_shared<std::atomic<bool>>(false);

  QNetworkRequest req{QUrl(url)};
  configureRequest(req, isPost);
  LOG_DEBUG("http {} {}", isPost ? "POST" : "GET", url.toStdString());

  QNetworkReply* reply =
      isPost ? nam_->post(req, jsonBody.toJson(QJsonDocument::Compact)) : nam_->get(req);

  auto resolve = [reply, promise, once](HttpResponse r) {
    std::call_once(*once, [&]() {
      promise->addResult(r);
      promise->finish();
      reply->deleteLater();
    });
  };

  auto* timer = new QTimer(reply);
  timer->setSingleShot(true);

  QObject::connect(reply, &QNetworkReply::finished, this, [this, reply, done, resolve]() {
    if (done->exchange(true)) return;
    HttpResponse r;
    if (reply->error() == QNetworkReply::OperationCanceledError) {
      r.error = QStringLiteral("请求超时");
      r.errorCode = err::Code::Network;
    } else {
      r.httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
      r.body = reply->readAll();
      r.error = reply->error() == QNetworkReply::NoError ? QString() : reply->errorString();
      r.errorCode = classifyError(r.httpStatus, reply->error());
      LOG_DEBUG("http done: status={} body={} bytes url={}", r.httpStatus, r.body.size(),
                reply->url().toString().toStdString());
      if (r.errorCode == err::Code::SessionExpired) emit sessionExpiredDetected();
    }
    resolve(r);
  });

  QObject::connect(timer, &QTimer::timeout, reply, [timeoutMs, done, resolve]() {
    if (done->exchange(true)) return;
    HttpResponse r;
    r.error = QStringLiteral("请求超时（%1ms）").arg(timeoutMs);
    r.errorCode = err::Code::Network;
    resolve(r);
  });

  timer->start(timeoutMs);
  return future;
}

}  // namespace alg
