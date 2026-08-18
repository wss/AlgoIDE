#include "ui/submit_list_model.h"

#include <QHash>
#include <utility>

namespace alg {

SubmissionListModel::SubmissionListModel(QObject* parent) : QAbstractListModel(parent) {}

void SubmissionListModel::setRecords(QVector<SubmissionRecord> records) {
  beginResetModel();
  records_ = std::move(records);
  endResetModel();
}

void SubmissionListModel::clear() {
  setRecords({});
}

int SubmissionListModel::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : records_.size();
}

QVariant SubmissionListModel::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() < 0 || index.row() >= records_.size()) return {};
  const SubmissionRecord& record = records_.at(index.row());
  switch (role) {
    case Qt::DisplayRole:
      return QStringLiteral("#%1 · %2 · %3")
          .arg(record.problemId, record.status, record.submittedAt);
    case RecordIdRole:
      return record.id;
    case StatusRole:
      return record.status;
    case ProblemIdRole:
      return record.problemId;
    case SubmittedAtRole:
      return record.submittedAt;
    case DetailRole:
      return record.detail;
    default:
      return {};
  }
}

QHash<int, QByteArray> SubmissionListModel::roleNames() const {
  return {
      {Qt::DisplayRole, "display"},
      {RecordIdRole, "recordId"},
      {StatusRole, "status"},
      {ProblemIdRole, "problemId"},
      {SubmittedAtRole, "submittedAt"},
      {DetailRole, "detail"},
  };
}

}  // namespace alg
