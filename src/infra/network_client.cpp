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

void NetworkClient::configureRequest(QNetworkRequest& req) const {
  req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
  req.setRawHeader("User-Agent", kUserAgent);
  if (cookieProvider_) {
    const QByteArray cookie = cookieProvider_(req.url());
    if (!cookie.isEmpty()) req.setRawHeader("Cookie", cookie);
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
  configureRequest(req);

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
