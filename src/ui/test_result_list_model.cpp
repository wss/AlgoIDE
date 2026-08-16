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

TestResult TestResultListModel::resultAt(int row) const {
  return (row >= 0 && row < results_.size()) ? results_.at(row) : TestResult{};
}

int TestResultListModel::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : results_.size();
}

QVariant TestResultListModel::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() < 0 || index.row() >= results_.size()) return {};
  const TestResult& result = results_.at(index.row());
  switch (role) {
    case Qt::DisplayRole: {
      // 失败用例保持「用例 N：失败」，超时/崩溃追加后缀（H7）。
      QString status = result.passed ? QStringLiteral("通过") : QStringLiteral("失败");
      if (!result.passed) {
        if (result.crashed)
          status += QStringLiteral(" · 异常退出");
        else if (result.timedOut)
          status += QStringLiteral(" · 超时");
      }
      return result.caseId.isEmpty()
                 ? QStringLiteral("用例 %1：%2").arg(result.caseIndex + 1).arg(status)
                 : QStringLiteral("%1：%2").arg(result.caseId).arg(status);
    }
    case CaseIndexRole:
      return result.caseIndex;
    case PassedRole:
      return result.passed;
    case ExpectedRole:
      return result.expected;
    case ActualRole:
      return result.actual;
    case DurationRole:
      return result.durationMs;
    case ExitCodeRole:
      return result.exitCode;
    case TimedOutRole:
      return result.timedOut;
    case CrashedRole:
      return result.crashed;
    default:
      return {};
  }
}

}  // namespace alg
