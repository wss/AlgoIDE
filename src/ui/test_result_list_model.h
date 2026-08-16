#pragma once

#include <QAbstractListModel>
#include <QVector>

#include "core/test_engine.h"

namespace alg {

// 测试结果列表模型（TDD 6.12.2 / 6.12.5 MVD）。
// 消费 TestResult 新增字段 exitCode/durationMs/timedOut/crashed（core/test_engine.h）。
class TestResultListModel : public QAbstractListModel {
  Q_OBJECT

  public:
  enum Roles {
    CaseIndexRole = Qt::UserRole + 1,
    PassedRole,
    ExpectedRole,
    ActualRole,
    DurationRole,   // 耗时（double，ms）
    ExitCodeRole,   // 退出码（int）
    TimedOutRole,   // 是否超时（bool）
    CrashedRole,    // 是否异常退出（bool）
  };

  explicit TestResultListModel(QObject* parent = nullptr);

  void setResults(QVector<TestResult> results);
  void clear();
  TestResult resultAt(int row) const;

  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role) const override;

  private:
  QVector<TestResult> results_;
};

}  // namespace alg
