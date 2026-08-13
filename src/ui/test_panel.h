#pragma once

#include <QWidget>

#include "common/test_case.h"
#include "core/test_engine.h"

class QLabel;
class QListView;
class QPushButton;

namespace alg {

class CaseListModel;
class TestResultListModel;

// 测试面板（TDD 7.1 / 6.12.2 / PRD 8.5）：用例管理 + 运行全部用例 + 结果列表。
// 用例 CRUD 只发信号，由 Application 经 WorkspaceManager 落盘后 setCases 回灌。
class TestPanel : public QWidget {
  Q_OBJECT

 public:
  explicit TestPanel(QWidget* parent = nullptr);

  void setResults(QVector<TestResult> results);
  void setCases(QVector<TestCase> cases);
  void setCaseCount(int count);
  int passedCount() const;

 signals:
  void testRequested();
  // 保存用例：file 为空 = 新增（Application 分配编号）；非空 = 覆盖。
  void caseSaveRequested(const alg::TestCase& c);
  void caseDeleteRequested(const QString& file);
  void caseToggleRequested(const QString& file, bool enabled);

 private:
  TestCase selectedCase() const;
  void openEditDialog(const TestCase* preset);

  QPushButton* runButton_ = nullptr;
  QPushButton* addButton_ = nullptr;
  QPushButton* editButton_ = nullptr;
  QPushButton* deleteButton_ = nullptr;
  QPushButton* toggleButton_ = nullptr;
  QLabel* summaryLabel_ = nullptr;
  QListView* caseList_ = nullptr;
  QListView* resultList_ = nullptr;
  CaseListModel* caseModel_ = nullptr;
  TestResultListModel* resultModel_ = nullptr;
};

}  // namespace alg
