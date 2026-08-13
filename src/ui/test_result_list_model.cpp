#include "ui/test_result_list_model.h"

#include <utility>

namespace alg {

TestResultListModel::TestResultListModel(QObject* parent) : QAbstractListModel(parent) {}

void TestResultListModel::setResults(QVector<TestResult> results) {
  beginResetModel();
  results_ = std::move(results);
  endResetModel();
}

void TestResultListModel::clear() {
  setResults({});
}

int TestResultListModel::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : results_.size();
}

QVariant TestResultListModel::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() < 0 || index.row() >= results_.size()) return {};
  const TestResult& result = results_.at(index.row());
  switch (role) {
    case Qt::DisplayRole:
      return result.caseId.isEmpty()
                 ? QStringLiteral("用例 %1：%2")
                       .arg(result.caseIndex + 1)
                       .arg(result.passed ? QStringLiteral("通过") : QStringLiteral("失败"))
                 : QStringLiteral("%1：%2")
                       .arg(result.caseId)
                       .arg(result.passed ? QStringLiteral("通过") : QStringLiteral("失败"));
    case CaseIndexRole:
      return result.caseIndex;
    case PassedRole:
      return result.passed;
    case ExpectedRole:
      return result.expected;
    case ActualRole:
      return result.actual;
    default:
      return {};
  }
}

}  // namespace alg
