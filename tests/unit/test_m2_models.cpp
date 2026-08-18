#include <gtest/gtest.h>

#include "ui/case_list_model.h"
#include "ui/error_list_model.h"
#include "ui/submit_list_model.h"
#include "ui/test_result_list_model.h"

TEST(ErrorListModelTest, SetErrorsExposesRoles) {
  alg::ErrorListModel model;
  alg::CompileErrorItem item;
  item.file = "solution.cpp";
  item.line = 3;
  item.column = 5;
  item.message = "expected ';'";
  model.setErrors({item});

  ASSERT_EQ(model.rowCount(), 1);
  EXPECT_TRUE(model.data(model.index(0), Qt::DisplayRole).toString().contains("solution.cpp:3"));
  EXPECT_EQ(model.data(model.index(0), alg::ErrorListModel::LineRole).toInt(), 3);
  EXPECT_EQ(model.data(model.index(0), alg::ErrorListModel::MessageRole).toString(),
            "expected ';'");
  EXPECT_EQ(model.errorAt(0).line, 3);

  model.clear();
  EXPECT_EQ(model.rowCount(), 0);
}

TEST(TestResultListModelTest, SetResultsExposesPassedAndText) {
  alg::TestResultListModel model;
  alg::TestResult passed;
  passed.caseIndex = 0;
  passed.passed = true;
  passed.expected = "[0,1]";
  passed.actual = "[0,1]";
  alg::TestResult failed;
  failed.caseIndex = 1;
  failed.passed = false;
  failed.expected = "[1,0]";
  failed.actual = "[0,1]";
  failed.exitCode = 1;
  failed.durationMs = 12.5;
  model.setResults({passed, failed});

  ASSERT_EQ(model.rowCount(), 2);
  EXPECT_TRUE(model.data(model.index(0), Qt::DisplayRole).toString().contains("通过"));
  EXPECT_TRUE(model.data(model.index(1), Qt::DisplayRole).toString().contains("失败"));
  EXPECT_TRUE(model.data(model.index(0), alg::TestResultListModel::PassedRole).toBool());
  EXPECT_FALSE(model.data(model.index(1), alg::TestResultListModel::PassedRole).toBool());
  EXPECT_EQ(model.data(model.index(0), alg::TestResultListModel::ExpectedRole).toString(), "[0,1]");
  EXPECT_EQ(model.data(model.index(1), alg::TestResultListModel::ActualRole).toString(), "[0,1]");
  // 新增字段角色（H7）
  EXPECT_EQ(model.data(model.index(1), alg::TestResultListModel::ExitCodeRole).toInt(), 1);
  EXPECT_DOUBLE_EQ(
      model.data(model.index(1), alg::TestResultListModel::DurationRole).toDouble(), 12.5);
  EXPECT_FALSE(model.data(model.index(1), alg::TestResultListModel::TimedOutRole).toBool());
  EXPECT_FALSE(model.data(model.index(1), alg::TestResultListModel::CrashedRole).toBool());
}

TEST(TestResultListModelTest, TimeoutAndCrashSuffixInDisplay) {
  alg::TestResultListModel model;
  alg::TestResult timedOut;
  timedOut.caseIndex = 0;
  timedOut.passed = false;
  timedOut.timedOut = true;
  timedOut.expected = "1";
  timedOut.actual = "2";
  alg::TestResult crashed;
  crashed.caseIndex = 1;
  crashed.passed = false;
  crashed.crashed = true;
  crashed.exitCode = 3;
  crashed.expected = "1";
  crashed.actual = "2";
  model.setResults({timedOut, crashed});

  ASSERT_EQ(model.rowCount(), 2);
  EXPECT_TRUE(model.data(model.index(0), Qt::DisplayRole).toString().contains("超时"));
  EXPECT_TRUE(model.data(model.index(1), Qt::DisplayRole).toString().contains("异常退出"));
  EXPECT_TRUE(model.data(model.index(0), alg::TestResultListModel::TimedOutRole).toBool());
  EXPECT_TRUE(model.data(model.index(1), alg::TestResultListModel::CrashedRole).toBool());
  EXPECT_EQ(model.data(model.index(1), alg::TestResultListModel::ExitCodeRole).toInt(), 3);
}

TEST(CaseListModelTest, SetCasesExposesRoles) {
  alg::CaseListModel model;
  alg::TestCase sample;
  sample.file = "case_001";
  sample.input = "[2,7,11,15]\n9";
  sample.expectedOutput = "[0,1]";
  sample.source = "sample";
  sample.enabled = true;
  alg::TestCase custom;
  custom.file = "case_002";
  custom.input = "[3,3]\n6";
  custom.expectedOutput = "[0,1]";
  custom.source = "custom";
  custom.enabled = false;
  model.setCases({sample, custom});

  ASSERT_EQ(model.rowCount(), 2);
  EXPECT_EQ(model.data(model.index(0), alg::CaseListModel::FileRole).toString(), "case_001");
  EXPECT_EQ(model.data(model.index(0), alg::CaseListModel::SourceRole).toString(), "sample");
  EXPECT_TRUE(model.data(model.index(0), alg::CaseListModel::EnabledRole).toBool());
  EXPECT_EQ(model.data(model.index(0), Qt::DisplayRole).toString(),
            QStringLiteral("case_001 · 示例"));
  EXPECT_FALSE(model.data(model.index(1), alg::CaseListModel::EnabledRole).toBool());
  EXPECT_EQ(model.data(model.index(1), Qt::DisplayRole).toString(),
            QStringLiteral("case_002 · 自定义 · 已停用"));
  EXPECT_EQ(model.data(model.index(1), alg::CaseListModel::RunStatusRole).toInt(),
            static_cast<int>(alg::CaseListModel::RunStatus::Disabled));
  EXPECT_EQ(model.caseAt(0).expectedOutput, "[0,1]");

  alg::TestResult pass;
  pass.caseIndex = 0;
  pass.caseId = "case_001";
  pass.passed = true;
  pass.expected = "[0,1]";
  pass.actual = "[0,1]";
  model.setResults({pass});
  EXPECT_EQ(model.data(model.index(0), alg::CaseListModel::RunStatusRole).toInt(),
            static_cast<int>(alg::CaseListModel::RunStatus::Passed));
  EXPECT_EQ(model.data(model.index(0), alg::CaseListModel::ActualRole).toString(), "[0,1]");
  EXPECT_EQ(model.passedCount(), 1);
  const auto roles = model.roleNames();
  EXPECT_EQ(roles.value(alg::CaseListModel::FileRole), QByteArray("file"));
  EXPECT_EQ(roles.value(alg::CaseListModel::ActualRole), QByteArray("actual"));
  EXPECT_EQ(roles.value(alg::CaseListModel::RunStatusRole), QByteArray("runStatus"));
}

TEST(SubmissionListModelTest, SetRecordsExposesRoles) {
  alg::SubmissionListModel model;
  alg::SubmissionRecord r;
  r.id = 1;
  r.problemId = "1";
  r.status = "Accepted";
  r.submittedAt = "2026-08-12T10:00:00.000+08:00";
  r.detail = "{\"statusMsg\":\"Accepted\"}";
  model.setRecords({r});

  ASSERT_EQ(model.rowCount(), 1);
  EXPECT_EQ(model.data(model.index(0), alg::SubmissionListModel::RecordIdRole).toInt(), 1);
  EXPECT_EQ(model.data(model.index(0), alg::SubmissionListModel::StatusRole).toString(),
            "Accepted");
  EXPECT_EQ(model.data(model.index(0), alg::SubmissionListModel::ProblemIdRole).toString(), "1");
  EXPECT_TRUE(model.data(model.index(0), Qt::DisplayRole).toString().contains("Accepted"));
  const auto roles = model.roleNames();
  EXPECT_EQ(roles.value(alg::SubmissionListModel::RecordIdRole), QByteArray("recordId"));
  EXPECT_EQ(roles.value(alg::SubmissionListModel::StatusRole), QByteArray("status"));

  model.clear();
  EXPECT_EQ(model.rowCount(), 0);
}
