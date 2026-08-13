#include <QCoreApplication>
#include <QEventLoop>
#include <QFuture>
#include <QFutureWatcher>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

#include <gtest/gtest.h>

#include "infra/network_client.h"

namespace {

using alg::HttpResponse;
using alg::NetworkClient;
using alg::err::Code;

// 极简本地 HTTP 服务（纯异步，不阻塞主线程）：回显请求体，可配置状态码。
// 收到的完整请求记录在 lastRequest_。
class HttpServer {
 public:
  HttpServer() {
    server_ = new QTcpServer;
    QObject::connect(server_, &QTcpServer::newConnection, server_, [this]() {
      auto* socket = server_->nextPendingConnection();
      socket->setParent(server_);
      // 逐块累积请求，直到收到 \r\n\r\n
      auto* buffer = new QByteArray;
      QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket, buffer]() {
        buffer->append(socket->readAll());
        const int headerEnd = buffer->indexOf("\r\n\r\n");
        if (headerEnd < 0) return;
        const QByteArray request = *buffer;
        const QByteArray body = request.mid(headerEnd + 4);

        QByteArray response = "HTTP/1.1 " + statusText_ +
                              "\r\n"
                              "Content-Type: application/json\r\n"
                              "Content-Length: " +
                              QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" +
                              body;
        socket->write(response);
        socket->flush();
        socket->disconnectFromHost();
        socket->deleteLater();
        buffer->clear();

        lastRequest_ = request;
        requestCount_++;
      });
    });
  }

  bool listen() { return server_->listen(QHostAddress::LocalHost, 0); }

  int port() const { return server_->serverPort(); }
  int requestCount() const { return requestCount_; }
  QByteArray lastRequest() const { return lastRequest_; }
  void setStatusText(const QByteArray& text) { statusText_ = text; }

 private:
  QTcpServer* server_ = nullptr;
  QByteArray statusText_ = "200 OK";
  QByteArray lastRequest_;
  int requestCount_ = 0;
};

// 跑事件循环直到 future 完成（QFutureWatcher + QEventLoop）。
template <typename T>
T waitFor(QFuture<T> future) {
  QFutureWatcher<T> watcher;
  watcher.setFuture(future);
  QEventLoop loop;
  QObject::connect(&watcher, &QFutureWatcher<T>::finished, &loop, &QEventLoop::quit);
  loop.exec();
  return future.result();
}

TEST(NetworkClientTest, PostsJsonAndReceivesEcho) {
  HttpServer srv;
  ASSERT_TRUE(srv.listen());

  NetworkClient client;
  const QJsonObject body{{"hello", "world"}};
  const auto r = waitFor(client.postJson(
      QStringLiteral("http://127.0.0.1:%1/graphql/").arg(srv.port()), QJsonDocument(body)));

  EXPECT_EQ(r.errorCode, Code::Ok);
  EXPECT_EQ(r.httpStatus, 200);
  EXPECT_EQ(r.error, QString());

  const QJsonDocument echoed = QJsonDocument::fromJson(r.body);
  EXPECT_EQ(echoed.object().value("hello").toString(), "world");
  EXPECT_TRUE(srv.lastRequest().startsWith("POST /graphql/"));
  // Qt 会把请求头名小写化（content-type），用大小写不敏感断言
  EXPECT_TRUE(QString::fromUtf8(srv.lastRequest())
                  .contains("Content-Type: application/json", Qt::CaseInsensitive));
}

TEST(NetworkClientTest, GetWorks) {
  HttpServer srv;
  ASSERT_TRUE(srv.listen());

  NetworkClient client;
  const auto r =
      waitFor(client.get(QStringLiteral("http://127.0.0.1:%1/check/abc").arg(srv.port())));
  EXPECT_EQ(r.httpStatus, 200);
  EXPECT_TRUE(srv.lastRequest().startsWith("GET /check/abc"));
}

TEST(NetworkClientTest, ClassifiesHttpErrors) {
  HttpServer srv;
  ASSERT_TRUE(srv.listen());
  srv.setStatusText("401 Unauthorized");

  NetworkClient client;
  const auto r =
      waitFor(client.get(QStringLiteral("http://127.0.0.1:%1/graphql/").arg(srv.port())));
  EXPECT_EQ(r.httpStatus, 401);
  EXPECT_EQ(r.errorCode, Code::SessionExpired);
}

TEST(NetworkClientTest, EmitsSessionExpiredSignalOn401) {
  HttpServer srv;
  ASSERT_TRUE(srv.listen());
  srv.setStatusText("401 Unauthorized");

  NetworkClient client;
  QSignalSpy spy(&client, &alg::NetworkClient::sessionExpiredDetected);
  const auto r =
      waitFor(client.get(QStringLiteral("http://127.0.0.1:%1/graphql/").arg(srv.port())));
  EXPECT_EQ(r.errorCode, Code::SessionExpired);
  QTest::qWait(50);
  EXPECT_EQ(spy.count(), 1);
}

TEST(NetworkClientTest, InjectsCookieHeaderFromProvider) {
  HttpServer srv;
  ASSERT_TRUE(srv.listen());

  NetworkClient client;
  client.setCookieProvider([](const QUrl& url) {
    return url.host() == QLatin1String("127.0.0.1") ? QByteArray("session=abc; csrftoken=xyz")
                                                    : QByteArray();
  });
  const auto r =
      waitFor(client.get(QStringLiteral("http://127.0.0.1:%1/graphql/").arg(srv.port())));
  EXPECT_EQ(r.httpStatus, 200);
  EXPECT_TRUE(QString::fromUtf8(srv.lastRequest())
                  .contains("Cookie: session=abc; csrftoken=xyz", Qt::CaseInsensitive));
}

TEST(NetworkClientTest, CookieProviderReceivesRequestUrl) {
  HttpServer srv;
  ASSERT_TRUE(srv.listen());

  NetworkClient client;
  QList<QUrl> seen;
  client.setCookieProvider([&seen](const QUrl& url) {
    seen << url;
    return QByteArray("k=v");
  });
  const auto r =
      waitFor(client.get(QStringLiteral("http://127.0.0.1:%1/check/abc").arg(srv.port())));
  EXPECT_EQ(r.httpStatus, 200);
  ASSERT_EQ(seen.size(), 1);
  EXPECT_EQ(seen[0].path(), QStringLiteral("/check/abc"));
}

TEST(NetworkClientTest, EmptyProviderOmitsCookieHeader) {
  HttpServer srv;
  ASSERT_TRUE(srv.listen());

  NetworkClient client;
  client.setCookieProvider([](const QUrl&) { return QByteArray(); });
  const auto r = waitFor(client.get(QStringLiteral("http://127.0.0.1:%1/").arg(srv.port())));
  EXPECT_EQ(r.httpStatus, 200);
  EXPECT_FALSE(QString::fromUtf8(srv.lastRequest())
                   .contains(QStringLiteral("Cookie:"), Qt::CaseInsensitive));
}

// M3（TDD 6.2.1 联调）：POST 附加浏览器级请求头 Origin / Referer（probe 已示范）。
TEST(NetworkClientTest, PostAddsBrowserHeaders) {
  HttpServer srv;
  ASSERT_TRUE(srv.listen());

  NetworkClient client;
  const auto r = waitFor(client.postJson(
      QStringLiteral("http://127.0.0.1:%1/problems/two-sum/submit/").arg(srv.port()),
      QJsonDocument(QJsonObject{{"lang", "cpp"}})));
  EXPECT_EQ(r.errorCode, Code::Ok);
  const QString req = QString::fromUtf8(srv.lastRequest());
  EXPECT_TRUE(req.contains("Origin: http://127.0.0.1", Qt::CaseInsensitive));
  EXPECT_TRUE(req.contains(QStringLiteral("Referer: http://127.0.0.1:%1/problems/two-sum/submit/")
                               .arg(srv.port()),
                           Qt::CaseInsensitive));
}

TEST(NetworkClientTest, InjectsCsrfTokenOnPost) {
  HttpServer srv;
  ASSERT_TRUE(srv.listen());

  NetworkClient client;
  client.setCsrfTokenProvider([](const QUrl& url) {
    return url.path().contains("submit") ? QByteArray("tok123") : QByteArray();
  });
  const auto r = waitFor(client.postJson(
      QStringLiteral("http://127.0.0.1:%1/problems/two-sum/submit/").arg(srv.port()),
      QJsonDocument(QJsonObject{{"lang", "cpp"}})));
  EXPECT_EQ(r.errorCode, Code::Ok);
  EXPECT_TRUE(QString::fromUtf8(srv.lastRequest())
                  .contains("x-csrftoken: tok123", Qt::CaseInsensitive));
}

TEST(NetworkClientTest, GetOmitsBrowserHeaders) {
  HttpServer srv;
  ASSERT_TRUE(srv.listen());

  NetworkClient client;
  client.setCsrfTokenProvider([](const QUrl&) { return QByteArray("tok"); });
  const auto r =
      waitFor(client.get(QStringLiteral("http://127.0.0.1:%1/check/abc").arg(srv.port())));
  EXPECT_EQ(r.httpStatus, 200);
  const QString req = QString::fromUtf8(srv.lastRequest());
  EXPECT_FALSE(req.contains("Origin:", Qt::CaseInsensitive));
  EXPECT_FALSE(req.contains("x-csrftoken:", Qt::CaseInsensitive));
}

}  // namespace
