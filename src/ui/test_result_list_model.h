#pragma once

#include <QAbstractListModel>
#include <QVector>

#include "core/test_engine.h"

namespace alg {

// 测试结果列表模型（TDD 6.12.2 / 6.12.5 MVD）。
class TestResultListModel : public QAbstractListModel {
  Q_OBJECT

 public:
  enum Roles {
    CaseIndexRole = Qt::UserRole + 1,
    PassedRole,
    ExpectedRole,
    ActualRole,
  };

  explicit TestResultListModel(QObject* parent = nullptr);

  void setResults(QVector<TestResult> results);
  void clear();

  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role) const override;

 private:
  QVector<TestResult> results_;
};

}  // namespace alg
