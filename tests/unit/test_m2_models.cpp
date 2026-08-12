#include <gtest/gtest.h>

#include "ui/error_list_model.h"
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
  model.setResults({passed, failed});

  ASSERT_EQ(model.rowCount(), 2);
  EXPECT_TRUE(model.data(model.index(0), Qt::DisplayRole).toString().contains("通过"));
  EXPECT_TRUE(model.data(model.index(1), Qt::DisplayRole).toString().contains("失败"));
  EXPECT_TRUE(model.data(model.index(0), alg::TestResultListModel::PassedRole).toBool());
  EXPECT_FALSE(model.data(model.index(1), alg::TestResultListModel::PassedRole).toBool());
  EXPECT_EQ(model.data(model.index(0), alg::TestResultListModel::ExpectedRole).toString(), "[0,1]");
  EXPECT_EQ(model.data(model.index(1), alg::TestResultListModel::ActualRole).toString(), "[0,1]");
}
