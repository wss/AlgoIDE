#include "ui/error_list_model.h"

#include <QHash>
#include <utility>

namespace alg {

ErrorListModel::ErrorListModel(QObject* parent) : QAbstractListModel(parent) {}

void ErrorListModel::setErrors(QVector<CompileErrorItem> errors) {
  beginResetModel();
  errors_ = std::move(errors);
  endResetModel();
}

void ErrorListModel::clear() {
  setErrors({});
}

int ErrorListModel::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : errors_.size();
}

QVariant ErrorListModel::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() < 0 || index.row() >= errors_.size()) return {};
  const CompileErrorItem& item = errors_.at(index.row());
  switch (role) {
    case Qt::DisplayRole:
      return QStringLiteral("%1:%2: %3").arg(item.file, QString::number(item.line), item.message);
    case FileRole:
      return item.file;
    case LineRole:
      return item.line;
    case ColumnRole:
      return item.column;
    case MessageRole:
      return item.message;
    default:
      return {};
  }
}

QHash<int, QByteArray> ErrorListModel::roleNames() const {
  return {
      {Qt::DisplayRole, "display"},
      {FileRole, "file"},
      {LineRole, "line"},
      {ColumnRole, "column"},
      {MessageRole, "message"},
  };
}

CompileErrorItem ErrorListModel::errorAt(int row) const {
  return (row >= 0 && row < errors_.size()) ? errors_.at(row) : CompileErrorItem{};
}

}  // namespace alg
