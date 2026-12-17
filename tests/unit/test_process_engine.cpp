#include <QElapsedTimer>
#include <QEventLoop>
#include <QFuture>
#include <QFutureWatcher>
#include <QTimer>
#include <QDir>
#include <QTemporaryDir>

#include <gtest/gtest.h>

#include "infra/process_engine.h"

namespace {

#ifndef ALGOIDE_PROC_CHILD_PATH
#error "ALGOIDE_PROC_CHILD_PATH 未定义（CMake 注入）"
#endif

template <typename T>
T waitFor(QFuture<T> future, int timeoutMs = 5000) {
  QFutureWatcher<T> watcher;
  watcher.setFuture(future);
  QEventLoop loop;
  QObject::connect(&watcher, &QFutureWatcher<T>::finished, &loop, &QEventLoop::quit);
  QTimer timer;
  timer.setSingleShot(true);
  QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
  timer.start(timeoutMs);
  loop.exec();
  return watcher.result();
}

}  // namespace

TEST(ProcessEngineTest, RunsAndCapturesStdout) {
  alg::ProcessEngine engine;
  alg::ProcessRequest req;
  req.programPath = QString::fromUtf8(ALGOIDE_PROC_CHILD_PATH);
  req.args = {"--echo"};
  req.stdinData = "hello stdin\n";

  const auto result = waitFor(engine.run(req));
  EXPECT_TRUE(result.started);
  EXPECT_EQ(result.exitCode, 0);
  EXPECT_EQ(result.stdoutData, "hello stdin\n");
  EXPECT_FALSE(result.timedOut);
}

TEST(ProcessEngineTest, PrependsRuntimePathWithoutChangingParentEnvironment) {
  QTemporaryDir runtime;
  ASSERT_TRUE(runtime.isValid());
  const QByteArray parentPath = qgetenv("PATH");
  alg::ProcessEngine engine;
  engine.setRuntimePath(runtime.path());
  alg::ProcessRequest req;
  req.programPath = QString::fromUtf8(ALGOIDE_PROC_CHILD_PATH);
  req.args = {"--print-path"};

  const auto result = waitFor(engine.run(req));
  ASSERT_TRUE(result.started);
  ASSERT_EQ(result.exitCode, 0);
  const QString prefix = runtime.path() + QDir::listSeparator();
  EXPECT_TRUE(result.stdoutData.startsWith(prefix.toUtf8())) << result.stdoutData.toStdString();
  EXPECT_EQ(qgetenv("PATH"), parentPath);
}

TEST(ProcessEngineTest, CapturesExitCode) {
  alg::ProcessEngine engine;
  alg::ProcessRequest req;
  req.programPath = QString::fromUtf8(ALGOIDE_PROC_CHILD_PATH);
  req.args = {"--fail"};

  const auto result = waitFor(engine.run(req));
  EXPECT_TRUE(result.started);
  EXPECT_EQ(result.exitCode, 3);
}

TEST(ProcessEngineTest, TimesOutAndKillsProcessTree) {
  alg::ProcessEngine engine;
  alg::ProcessRequest req;
  req.programPath = QString::fromUtf8(ALGOIDE_PROC_CHILD_PATH);
  req.args = {"--sleep", "60000"};
  req.timeoutMs = 500;

  QElapsedTimer timer;
  timer.start();
  const auto result = waitFor(engine.run(req), 10000);
  EXPECT_TRUE(result.timedOut);
  EXPECT_TRUE(result.started);
  EXPECT_LT(timer.elapsed(), 8000);  // 超时后立即结束，不应等满 60s
}

TEST(ProcessEngineTest, FailedToStartReportsError) {
  alg::ProcessEngine engine;
  alg::ProcessRequest req;
  req.programPath = QStringLiteral("Z:/definitely/not/exists.exe");

  const auto result = waitFor(engine.run(req));
  EXPECT_FALSE(result.started);
  EXPECT_FALSE(result.error.isEmpty());
}
