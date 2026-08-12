#include <QSignalSpy>

#include <gtest/gtest.h>

#include "core/runner_engine.h"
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
