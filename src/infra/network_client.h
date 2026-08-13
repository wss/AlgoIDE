#pragma once

#include <QByteArray>
#include <QFuture>
#include <QHash>
#include <QJsonDocument>
#include <QString>

#include "common/error_codes.h"

class QNetworkAccessManager;
class QNetworkReply;
class QNetworkRequest;

// 网络客户端（TDD 6.12.2 infra/network_client）。
// 职责：HTTP 封装（GET/POST）、Cookie 注入、超时、错误分类（映射 err::Code）。
// 全部异步返回 QFuture；请求完成经 Qt 信号回到发起线程。

namespace alg {

struct HttpResponse {
  int httpStatus = 0;  // 0 = 未收到响应
  QByteArray body;
  QString error;  // 网络层错误描述（空 = 无网络错误）
  err::Code errorCode = err::Code::Ok;
};

// 可替换的网络层接口：真实实现走 QNAM，测试用 FakeNetworkClient 注入。
class INetworkClient {
 public:
  virtual ~INetworkClient() = default;

  virtual QFuture<HttpResponse> get(const QString& url, int timeoutMs = 20000) = 0;
  virtual QFuture<HttpResponse> postJson(const QString& url, const QJsonDocument& body,
                                         int timeoutMs = 20000) = 0;
};

class NetworkClient : public QObject, public INetworkClient {
  Q_OBJECT
 public:
  explicit NetworkClient(QObject* parent = nullptr);
  ~NetworkClient() override;

  // Cookie 注入：每次请求前以目标 URL 取一次（WebEngine 会话管理器装配后连接过来，
  // 按 URL 筛选适用的 Cookie 并拼接 "k=v; k2=v2" 请求头）。
  void setCookieProvider(std::function<QByteArray(const QUrl&)> provider);
  // CSRF 注入：POST 请求前以目标 URL 取 csrftoken 值，非空时设 "x-csrftoken" 请求头
  // （TDD 6.2.1：提交接口要求 x-csrftoken 与 Cookie 中 csrftoken 一致）。
  void setCsrfTokenProvider(std::function<QByteArray(const QUrl&)> provider);

  QFuture<HttpResponse> get(const QString& url, int timeoutMs = 20000) override;
  QFuture<HttpResponse> postJson(const QString& url, const QJsonDocument& body,
                                 int timeoutMs = 20000) override;

 signals:
  // 任一请求收到 401/403（会话失效）时发出；由 Application 接 SessionManager。
  void sessionExpiredDetected();

 private:
  QFuture<HttpResponse> send(const QString& url, const QJsonDocument& jsonBody, bool isPost,
                             int timeoutMs);
  void configureRequest(QNetworkRequest& req, bool isPost) const;
  void onReplyFinished(QNetworkReply* reply, QPromise<HttpResponse> promise, int timeoutMs);

  QNetworkAccessManager* nam_ = nullptr;
  std::function<QByteArray(const QUrl&)> cookieProvider_;
  std::function<QByteArray(const QUrl&)> csrfTokenProvider_;
};

}  // namespace alg
