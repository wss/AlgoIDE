#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QVector>

#include "core/submission_service.h"

namespace alg {

// 提交历史列表模型（TDD 6.9 / 6.12.5 MVD）：行 = 一次提交记录。
class SubmissionListModel : public QAbstractListModel {
  Q_OBJECT

 public:
  enum Roles {
    RecordIdRole = Qt::UserRole + 1,
    StatusRole,
    ProblemIdRole,
    SubmittedAtRole,
    DetailRole,
  };

  explicit SubmissionListModel(QObject* parent = nullptr);

  void setRecords(QVector<SubmissionRecord> records);
  void clear();

  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

 private:
  QVector<SubmissionRecord> records_;
};

}  // namespace alg
