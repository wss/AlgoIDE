#include <QSignalSpy>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QProcessEnvironment>
#include <QScopeGuard>
#include <QTemporaryDir>

#include <gtest/gtest.h>

#include "core/runner_engine.h"
#include "core/toolchain_manager.h"
#include "infra/process_engine.h"

namespace {

#ifndef ALGOIDE_PROC_CHILD_PATH
#error "ALGOIDE_PROC_CHILD_PATH 未定义（CMake 注入）"
#endif

const QString kChild = QString::fromUtf8(ALGOIDE_PROC_CHILD_PATH);

}  // namespace

TEST(RunnerEngineTest, DispatchArgsFollowsModeRule) {
  EXPECT_EQ(alg::RunnerEngine::dispatchArgs("input", alg::RunMode::Run, false),
            QStringList{"--case"});
  EXPECT_TRUE(alg::RunnerEngine::dispatchArgs("input", alg::RunMode::Test, false).isEmpty());
  EXPECT_TRUE(alg::RunnerEngine::dispatchArgs("input", alg::RunMode::Run, true).isEmpty());
  EXPECT_TRUE(alg::RunnerEngine::dispatchArgs({}, alg::RunMode::Run, false).isEmpty());
}

TEST(RunnerEngineTest, ForwardsStdinInTestMode) {
  alg::ProcessEngine process;
  alg::RunnerEngine runner(&process);
  QSignalSpy spy(&runner, &alg::RunnerEngine::runFinished);

  runner.run(kChild, QString(), "hello stdin\n", alg::RunMode::Test,
             /*manualMode=*/false, 5000);
  ASSERT_TRUE(spy.wait(8000));
  ASSERT_EQ(spy.count(), 1);
  const auto result = spy.at(0).at(0).value<alg::RunResult>();
  EXPECT_TRUE(result.success);
  EXPECT_EQ(result.stdoutData, "hello stdin\n");
}

TEST(RunnerEngineTest, RunsDynamicCppBinaryWithOnlyInjectedToolchainPath) {
#ifdef Q_OS_WIN
  alg::ToolchainManager toolchain;
  const auto info = toolchain.detect();
  if (info.status != alg::ToolchainStatus::Ready)
    GTEST_SKIP() << "当前环境没有可用 g++，跳过动态运行库回归测试";
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  const QString source = dir.filePath(QStringLiteral("runtime.cpp"));
  const QString binary = dir.filePath(QStringLiteral("runtime.exe"));
  QFile file(source);
  ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
  file.write("#include <iostream>\n#include <vector>\n"
             "int main() { std::vector<int> v{20, 22}; int sum = 0;\n"
             "for (int n : v) sum += n; std::cout << \"runtime-ok:\" << sum << '\\n'; }\n");
  file.close();

  // 编译和运行均不使用外部 MinGW/Qt PATH；只由 ProcessEngine 注入检测到的 bin。
  const QString systemPath = qEnvironmentVariable("SystemRoot", QStringLiteral("C:/Windows")) +
                             QStringLiteral("/System32");
  QProcessEnvironment compilerEnvironment = QProcessEnvironment::systemEnvironment();
  compilerEnvironment.insert(QStringLiteral("PATH"), systemPath);
  QProcess compiler;
  compiler.setProcessEnvironment(compilerEnvironment);
  compiler.start(info.compilerPath, {QStringLiteral("-std=c++17"), source,
                                     QStringLiteral("-o"), binary});
  ASSERT_TRUE(compiler.waitForStarted(5000));
  ASSERT_TRUE(compiler.waitForFinished(90000));
  ASSERT_EQ(compiler.exitCode(), 0) << compiler.readAllStandardError().toStdString();

  const QByteArray originalPath = qgetenv("PATH");
  qputenv("PATH", systemPath.toUtf8());
  const auto restorePath = qScopeGuard([originalPath]() { qputenv("PATH", originalPath); });
  alg::ProcessEngine process;
  process.setRuntimePath(info.binDir);
  alg::RunnerEngine runner(&process);
  QSignalSpy spy(&runner, &alg::RunnerEngine::runFinished);
  runner.run(binary, dir.path(), {}, alg::RunMode::Test, false, 5000);
  ASSERT_TRUE(spy.wait(8000));
  ASSERT_EQ(spy.count(), 1);
  const auto result = spy.at(0).at(0).value<alg::RunResult>();
  EXPECT_TRUE(result.success) << result.error.toStdString();
  EXPECT_EQ(result.exitCode, 0);
  EXPECT_EQ(QString::fromUtf8(result.stdoutData).trimmed(), QStringLiteral("runtime-ok:42"));
#else
  GTEST_SKIP() << "此回归覆盖 Windows DLL 搜索路径";
#endif
}

TEST(RunnerEngineTest, TimesOutAndReportsTimedOut) {
  alg::ProcessEngine process;
  alg::RunnerEngine runner(&process);
  QSignalSpy spy(&runner, &alg::RunnerEngine::runFinished);

  runner.run(kChild, QString(), {}, alg::RunMode::Test,
             /*manualMode=*/false, /*timeoutMs=*/300, QStringList{"--sleep", "60000"});
  ASSERT_TRUE(spy.wait(8000));
  ASSERT_EQ(spy.count(), 1);
  const auto result = spy.at(0).at(0).value<alg::RunResult>();
  EXPECT_TRUE(result.timedOut);
  EXPECT_FALSE(result.success);
}
