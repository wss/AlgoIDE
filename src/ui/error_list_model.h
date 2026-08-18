#pragma once

#include <QAbstractListModel>
#include <QVector>

#include "core/compile_error.h"

namespace alg {

// 编译错误列表模型（TDD 6.12.2 / 6.12.5 MVD）：ErrorListModel 只持有数据，
// 展示文本由 Delegate/View 从角色取值。
class ErrorListModel : public QAbstractListModel {
  Q_OBJECT

 public:
  enum Roles {
    FileRole = Qt::UserRole + 1,
    LineRole,
    ColumnRole,
    MessageRole,
  };

  explicit ErrorListModel(QObject* parent = nullptr);

  void setErrors(QVector<CompileErrorItem> errors);
  void clear();

  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;
  CompileErrorItem errorAt(int row) const;

 private:
  QVector<CompileErrorItem> errors_;
};

}  // namespace alg
