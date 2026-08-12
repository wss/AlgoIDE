#include <QEventLoop>
#include <QHostAddress>
#include <QSignalSpy>
#include <QTcpSocket>
#include <QTest>
#include <QTimer>

#include <gtest/gtest.h>

#include "infra/callback_server.h"

namespace {

struct HttpReply {
  int status = 0;
  QByteArray body;
};

HttpReply sendRequest(int port, const QByteArray& rawRequest) {
  QTcpSocket socket;
  socket.connectToHost(QHostAddress::LocalHost, port);
  if (!socket.waitForConnected(2000)) return {};
  socket.write(rawRequest);
  socket.flush();

  // 服务器回调在应用事件循环中派发，需泵事件循环等待响应。
  QEventLoop loop;
  QTimer timer;
  timer.setSingleShot(true);
  QObject::connect(&socket, &QTcpSocket::readyRead, &loop, &QEventLoop::quit);
  QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
  timer.start(3000);
  loop.exec();

  QByteArray all;
  while (socket.bytesAvailable() || socket.waitForReadyRead(200)) all += socket.readAll();
  socket.disconnectFromHost();

  const int split = all.indexOf("\r\n\r\n");
  if (split < 0) return {};
  const QByteArray head = all.left(split);
  const QByteArray statusLine = head.split('\n').value(0).trimmed();
  const QList<QByteArray> tokens = statusLine.split(' ');
  return {tokens.size() >= 2 ? tokens.at(1).toInt() : 0, all.mid(split + 4)};
}

QByteArray postRequest(const QString& path, const QByteArray& host, const QByteArray& body,
                       const QByteArray& contentType = "application/x-www-form-urlencoded") {
  return "POST " + path.toUtf8() + " HTTP/1.1\r\nHost: " + host +
         "\r\nContent-Type: " + contentType +
         "\r\nContent-Length: " + QByteArray::number(body.size()) +
         "\r\nConnection: close\r\n\r\n" + body;
}

}  // namespace

TEST(CallbackServerTest, StartsAndServesBridgePage) {
  alg::CallbackServer server;
  ASSERT_TRUE(server.start());
  EXPECT_TRUE(server.isRunning());
  EXPECT_GT(server.port(), 0);
  EXPECT_EQ(server.tokenHex().size(), 64);
  EXPECT_TRUE(server.callbackPath().startsWith("/cb/"));
  EXPECT_EQ(server.bridgeUrl().host(), "127.0.0.1");

  const HttpReply reply = sendRequest(server.port(), "GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
  EXPECT_EQ(reply.status, 200);
  EXPECT_TRUE(reply.body.contains("AlgoIDE"));
  EXPECT_TRUE(reply.body.contains("leetcode.cn"));

  server.stop();
  EXPECT_FALSE(server.isRunning());
}

TEST(CallbackServerTest, ValidCallbackEmitsOnceAndInvalidates) {
  alg::CallbackServer server;
  ASSERT_TRUE(server.start());
  QSignalSpy spy(&server, &alg::CallbackServer::callbackReceived);

  const QByteArray host = "127.0.0.1:" + QByteArray::number(server.port());
  const QByteArray cookieBody = "cookie=LEETCODE_SESSION%3Dabc123";
  const HttpReply reply =
      sendRequest(server.port(), postRequest(server.callbackPath(), host, cookieBody));
  EXPECT_EQ(reply.status, 200);
  QTest::qWait(50);  // callbackReceived 已在 sendRequest 事件循环中发出
  ASSERT_EQ(spy.count(), 1);
  EXPECT_EQ(spy.at(0).at(0).toByteArray(), "LEETCODE_SESSION=abc123");

  // 一次性 token：第二次回调返回 404 且不再发信号。
  const HttpReply second =
      sendRequest(server.port(), postRequest(server.callbackPath(), host, cookieBody));
  // 成功回调后监听已关闭：连接被拒（status 0）或 404 均可，关键是信号不再发。
  EXPECT_NE(second.status, 200);
  QTest::qWait(50);
  EXPECT_EQ(spy.count(), 1);
  EXPECT_FALSE(server.isRunning());
}

TEST(CallbackServerTest, RejectsWrongHostOrPathWithoutSideEffects) {
  alg::CallbackServer server;
  ASSERT_TRUE(server.start());
  QSignalSpy spy(&server, &alg::CallbackServer::callbackReceived);

  const QByteArray body = "cookie=LEETCODE_SESSION%3Dabc123";
  const HttpReply badHost =
      sendRequest(server.port(), postRequest(server.callbackPath(), "localhost:1234", body));
  EXPECT_EQ(badHost.status, 404);

  const HttpReply badPath = sendRequest(
      server.port(), postRequest("/cb/" + QByteArray(64, '0'),
                                 "127.0.0.1:" + QByteArray::number(server.port()), body));
  EXPECT_EQ(badPath.status, 404);
  QTest::qWait(50);
  EXPECT_EQ(spy.count(), 0);
  EXPECT_TRUE(server.isRunning());  // token 未被消费

  // 正确的 Host + 路径仍可用。
  const HttpReply ok = sendRequest(
      server.port(),
      postRequest(server.callbackPath(), "127.0.0.1:" + QByteArray::number(server.port()), body));
  EXPECT_EQ(ok.status, 200);
  QTest::qWait(50);
  EXPECT_EQ(spy.count(), 1);
}

TEST(CallbackServerTest, TokenExpiresAfterTtl) {
  alg::CallbackServer server(/*ttlMs=*/50);
  ASSERT_TRUE(server.start());
  QSignalSpy spy(&server, &alg::CallbackServer::expired);
  QTest::qWait(300);
  EXPECT_EQ(spy.count(), 1);
  EXPECT_FALSE(server.isRunning());
}
