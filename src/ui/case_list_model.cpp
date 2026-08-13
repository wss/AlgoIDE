#include "ui/case_list_model.h"

#include <utility>

namespace alg {

CaseListModel::CaseListModel(QObject* parent) : QAbstractListModel(parent) {}

void CaseListModel::setCases(QVector<TestCase> cases) {
  beginResetModel();
  cases_ = std::move(cases);
  endResetModel();
}

void CaseListModel::clear() {
  setCases({});
}

int CaseListModel::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : cases_.size();
}

QVariant CaseListModel::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() < 0 || index.row() >= cases_.size()) return {};
  const TestCase& c = cases_.at(index.row());
  switch (role) {
    case Qt::DisplayRole: {
      const QString source = c.source == QLatin1String("sample") ? QStringLiteral("示例")
                                                                 : QStringLiteral("自定义");
      return QStringLiteral("%1 %2 · %3")
          .arg(c.enabled ? QStringLiteral("[✓]") : QStringLiteral("[✗]"), c.file, source);
    }
    case FileRole:
      return c.file;
    case InputRole:
      return c.input;
    case ExpectedRole:
      return c.expectedOutput;
    case EnabledRole:
      return c.enabled;
    case SourceRole:
      return c.source;
    default:
      return {};
  }
}

const TestCase& CaseListModel::caseAt(int row) const {
  static const TestCase empty;
  if (row < 0 || row >= cases_.size()) return empty;
  return cases_.at(row);
}

}  // namespace alg
