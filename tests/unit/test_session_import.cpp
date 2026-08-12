#include <QEventLoop>
#include <QFuture>
#include <QHostAddress>
#include <QPromise>
#include <QSignalSpy>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <gtest/gtest.h>

#include "common/session.h"
#include "core/problem_provider.h"
#include "core/session_import.h"
#include "core/session_manager.h"
#include "infra/callback_server.h"
#include "infra/secure_storage.h"
#include "infra/sqlite_store.h"

namespace {

struct HttpReply {
  int status = 0;
  QByteArray body;
};

struct FakeValidatorProvider : alg::IProblemProvider {
  bool valid = true;
  QString username = "algoide-test-user";

  QFuture<alg::ProblemListPage> fetchProblems(const alg::ProblemQuery& q) override {
    return ready(alg::ProblemListPage{});
  }
  QFuture<alg::ProblemDetail> fetchProblemDetail(const QString& titleSlug) override {
    return ready(alg::ProblemDetail{});
  }
  QFuture<alg::SubmitResponse> submit(const alg::Submission& s) override {
    return ready(alg::SubmitResponse{});
  }
  QFuture<alg::JudgeResult> pollSubmission(const QString& id) override {
    return ready(alg::JudgeResult{});
  }
  QFuture<alg::Session> validateSession() override {
    alg::Session s;
    s.valid = valid;
    s.username = username;
    return ready(s);
  }

 private:
  template <typename T>
  static QFuture<T> ready(const T& v) {
    QPromise<T> p;
    p.addResult(v);
    p.finish();
    return p.future();
  }
};

HttpReply sendPost(int port, const QByteArray& path, const QByteArray& host,
                   const QByteArray& body) {
  QTcpSocket socket;
  socket.connectToHost(QHostAddress::LocalHost, port);
  if (!socket.waitForConnected(2000)) return {};
  socket.write("POST " + path + " HTTP/1.1\r\nHost: " + host +
               "\r\nContent-Type: application/x-www-form-urlencoded"
               "\r\nContent-Length: " +
               QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
  socket.flush();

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
  const QList<QByteArray> tokens = all.left(split).split('\n').value(0).trimmed().split(' ');
  return {tokens.size() >= 2 ? tokens.at(1).toInt() : 0, all.mid(split + 4)};
}

}  // namespace

TEST(SessionImportTest, BridgeCallbackImportsValidatedSession) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("import_test.db")));
  alg::SecureStorage storage;
  alg::SessionManager manager(&storage, &store);
  alg::CallbackServer server;
  FakeValidatorProvider provider;

  alg::SessionImport importer(&server, &manager, &provider);
  QSignalSpy browserSpy(&importer, &alg::SessionImport::browserRequested);
  QSignalSpy finishedSpy(&importer, &alg::SessionImport::finished);

  ASSERT_TRUE(importer.start());
  ASSERT_EQ(browserSpy.count(), 1);
  EXPECT_EQ(browserSpy.at(0).at(0).toUrl(), server.bridgeUrl());
  EXPECT_TRUE(importer.isRunning());

  const QByteArray host = "127.0.0.1:" + QByteArray::number(server.port());
  const HttpReply reply = sendPost(server.port(), server.callbackPath().toUtf8(), host,
                                   "cookie=LEETCODE_SESSION%3Dabc");
  EXPECT_EQ(reply.status, 200);

  QTest::qWait(100);  // finished 可能在等待前已发出
  ASSERT_EQ(finishedSpy.count(), 1);
  EXPECT_TRUE(finishedSpy.at(0).at(0).toBool());
  EXPECT_FALSE(importer.isRunning());
  EXPECT_TRUE(manager.hasValidSession());
  EXPECT_EQ(manager.username(), "algoide-test-user");
  EXPECT_EQ(manager.sessionCookie(), "LEETCODE_SESSION=abc");
}

TEST(SessionImportTest, ManualImportRejectsInvalidSession) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("import_test.db")));
  alg::SecureStorage storage;
  alg::SessionManager manager(&storage, &store);
  alg::CallbackServer server;
  FakeValidatorProvider provider;
  provider.valid = false;

  alg::SessionImport importer(&server, &manager, &provider);
  QSignalSpy finishedSpy(&importer, &alg::SessionImport::finished);
  importer.importRaw("LEETCODE_SESSION=bad");

  QTest::qWait(100);
  ASSERT_EQ(finishedSpy.count(), 1);
  EXPECT_FALSE(finishedSpy.at(0).at(0).toBool());
  EXPECT_FALSE(finishedSpy.at(0).at(1).toString().isEmpty());
  EXPECT_FALSE(manager.hasValidSession());
  EXPECT_TRUE(manager.pendingCookie().isEmpty());
}

TEST(SessionImportTest, CancelStopsFlow) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("import_test.db")));
  alg::SecureStorage storage;
  alg::SessionManager manager(&storage, &store);
  alg::CallbackServer server;
  FakeValidatorProvider provider;

  alg::SessionImport importer(&server, &manager, &provider);
  QSignalSpy finishedSpy(&importer, &alg::SessionImport::finished);
  ASSERT_TRUE(importer.start());
  importer.cancel();
  ASSERT_EQ(finishedSpy.count(), 1);
  EXPECT_FALSE(finishedSpy.at(0).at(0).toBool());
  EXPECT_FALSE(importer.isRunning());
  EXPECT_FALSE(server.isRunning());
}
