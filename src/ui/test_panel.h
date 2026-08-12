#pragma once

#include <QWidget>

#include "core/test_engine.h"

class QLabel;
class QListView;
class QPushButton;

namespace alg {

class TestResultListModel;

// 测试面板（TDD 7.1 / 6.12.2）：运行全部用例 + 结果列表。
class TestPanel : public QWidget {
  Q_OBJECT

 public:
  explicit TestPanel(QWidget* parent = nullptr);

  void setResults(QVector<TestResult> results);
  void setCaseCount(int count);
  int passedCount() const;

 signals:
  void testRequested();

 private:
  QPushButton* runButton_ = nullptr;
  QLabel* summaryLabel_ = nullptr;
  QListView* listView_ = nullptr;
  TestResultListModel* model_ = nullptr;
};

}  // namespace alg
