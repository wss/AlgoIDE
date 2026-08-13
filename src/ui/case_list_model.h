#pragma once

#include <QAbstractListModel>
#include <QVector>

#include "common/test_case.h"

namespace alg {

// 用例列表模型（TDD 6.12.5 MVD / PRD 8.5）：行 = 一个本地测试用例。
class CaseListModel : public QAbstractListModel {
  Q_OBJECT

 public:
  enum Roles {
    FileRole = Qt::UserRole + 1,
    InputRole,
    ExpectedRole,
    EnabledRole,
    SourceRole,
  };

  explicit CaseListModel(QObject* parent = nullptr);

  void setCases(QVector<TestCase> cases);
  void clear();

  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role) const override;

  const TestCase& caseAt(int row) const;
  QVector<TestCase> cases() const { return cases_; }

 private:
  QVector<TestCase> cases_;
};

}  // namespace alg
