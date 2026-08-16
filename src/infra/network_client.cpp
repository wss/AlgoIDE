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
  // 但语义上是会话失效；其余 4xx/5xx 归 ServerError（审计 M4：与传输类网络错误区分）。
  if (httpStatus == 401 || httpStatus == 403) return err::Code::SessionExpired;
  if (httpStatus >= 400) return err::Code::ServerError;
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

QFuture<HttpResponse> NetworkClient::postJsonRetry(const QString& url, const QJsonDocument& body,
                                                   int maxRetries, int backoffMs, int timeoutMs) {
  // 指数退避重试（PRD 25.5，审计 H5）：仅传输类失败（Network）重试，退避 2s/4s/8s…；
  // HTTP 4xx/5xx、会话失效与业务错误直接透传。Qt 6.8 的 then 不解包嵌套 future，
  // 因此用 shared_ptr<std::function> 递归 + QTimer::singleShot 串接。
  auto promise = std::make_shared<QPromise<HttpResponse>>();
  QFuture<HttpResponse> future = promise->future();
  auto attempt = std::make_shared<std::function<void(int)>>();
  *attempt = [this, url, body, timeoutMs, maxRetries, backoffMs, promise, attempt](int retriesLeft) {
    postJson(url, body, timeoutMs)
        .then([this, url, body, timeoutMs, maxRetries, backoffMs, promise, attempt,
               retriesLeft](const HttpResponse& r) {
          const bool retryable = r.errorCode == err::Code::Network && retriesLeft > 0;
          if (!retryable) {
            promise->addResult(r);
            promise->finish();
            return;
          }
          const int delay = backoffMs << (maxRetries - retriesLeft);  // 2s, 4s, 8s…
          LOG_WARN("http retry in {}ms ({} retries left): {}", delay, retriesLeft - 1,
                   url.toStdString());
          QTimer::singleShot(delay, this,
                             [attempt, retriesLeft]() { (*attempt)(retriesLeft - 1); });
        });
  };
  (*attempt)(maxRetries);
  return future;
}

QFuture<HttpResponse> NetworkClient::getRetry(const QString& url, int maxRetries, int backoffMs,
                                              int timeoutMs) {
  // GET 版指数退避重试（题库状态快刷等只读接口，V1.9 增量拉取）
  auto promise = std::make_shared<QPromise<HttpResponse>>();
  QFuture<HttpResponse> future = promise->future();
  auto attempt = std::make_shared<std::function<void(int)>>();
  *attempt = [this, url, timeoutMs, maxRetries, backoffMs, promise, attempt](int retriesLeft) {
    get(url, timeoutMs).then([this, url, timeoutMs, maxRetries, backoffMs, promise, attempt,
                              retriesLeft](const HttpResponse& r) {
      const bool retryable = r.errorCode == err::Code::Network && retriesLeft > 0;
      if (!retryable) {
        promise->addResult(r);
        promise->finish();
        return;
      }
      const int delay = backoffMs << (maxRetries - retriesLeft);
      LOG_WARN("http GET retry in {}ms ({} retries left): {}", delay, retriesLeft - 1,
               url.toStdString());
      QTimer::singleShot(delay, this, [attempt, retriesLeft]() { (*attempt)(retriesLeft - 1); });
    });
  };
  (*attempt)(maxRetries);
  return future;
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

  QObject::connect(timer, &QTimer::timeout, reply, [reply, timeoutMs, done, resolve]() {
    if (done->exchange(true)) return;
    HttpResponse r;
    r.error = QStringLiteral("请求超时（%1ms）").arg(timeoutMs);
    r.errorCode = err::Code::Network;
    reply->abort();  // 审计 C#11：超时同时中止底层 reply，避免连接滞留
    resolve(r);
  });

  timer->start(timeoutMs);
  return future;
}

}  // namespace alg
