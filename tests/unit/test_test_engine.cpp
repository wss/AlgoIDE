#include <QSignalSpy>

#include <gtest/gtest.h>

#include "core/test_engine.h"

TEST(TestEngineTest, SplitsCasesAndComparesIgnoringWhitespace) {
  alg::RunResult run;
  run.stdoutData = "---CASE 0---\r\n[0,1]  \r\n---CASE 1---\r\n  [1,0]\r\n";

  alg::TestEngine engine;
  QSignalSpy spy(&engine, &alg::TestEngine::finished);
  engine.runAll(run, {"[0,1]", "[1,0]"});

  ASSERT_EQ(spy.count(), 1);
  const auto results = spy.at(0).at(0).value<QVector<alg::TestResult>>();
  ASSERT_EQ(results.size(), 2);
  EXPECT_TRUE(results.at(0).passed);
  EXPECT_EQ(results.at(0).actual, "[0,1]");
  EXPECT_TRUE(results.at(1).passed);
}

TEST(TestEngineTest, DetectsMismatchAndMissingCases) {
  alg::RunResult run;
  run.stdoutData = "---CASE 0---\nwrong output\n";

  alg::TestEngine engine;
  QSignalSpy spy(&engine, &alg::TestEngine::finished);
  engine.runAll(run, {"[0,1]", "[2,3]"});

  ASSERT_EQ(spy.count(), 1);
  const auto results = spy.at(0).at(0).value<QVector<alg::TestResult>>();
  ASSERT_EQ(results.size(), 2);
  EXPECT_FALSE(results.at(0).passed);
  EXPECT_FALSE(results.at(1).passed);  // 实际输出缺失 → Fail
  EXPECT_TRUE(results.at(1).actual.isEmpty());
}

TEST(TestEngineTest, MultiLineComparisonTrimsEachLine) {
  alg::RunResult run;
  run.stdoutData = "---CASE 0---\n  line1  \nline2\n";

  alg::TestEngine engine;
  QSignalSpy spy(&engine, &alg::TestEngine::finished);
  engine.runAll(run, {"line1\n  line2  "});

  ASSERT_EQ(spy.count(), 1);
  const auto results = spy.at(0).at(0).value<QVector<alg::TestResult>>();
  ASSERT_EQ(results.size(), 1);
  EXPECT_TRUE(results.at(0).passed);
}

TEST(TestEngineTest, CarriesCaseIdsToResults) {
  alg::RunResult run;
  run.stdoutData = "---CASE 0---\n[0,1]\n---CASE 1---\n[1,2]\n";

  alg::TestEngine engine;
  QSignalSpy spy(&engine, &alg::TestEngine::finished);
  engine.runAll(run, {"[0,1]", "[1,2]"}, {"case_001", "case_003"});

  ASSERT_EQ(spy.count(), 1);
  const auto results = spy.at(0).at(0).value<QVector<alg::TestResult>>();
  ASSERT_EQ(results.size(), 2);
  EXPECT_EQ(results.at(0).caseId, "case_001");
  EXPECT_EQ(results.at(1).caseId, "case_003");
}
