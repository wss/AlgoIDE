#pragma once

#include <QAbstractListModel>
#include <QVector>

#include "core/gdb_mi.h"

namespace alg {

class DebugStackModel : public QAbstractListModel {
  Q_OBJECT
 public:
  enum Roles { FuncRole = Qt::UserRole + 1, FileRole, LineRole, LevelRole };
  explicit DebugStackModel(QObject* parent = nullptr);
  void setFrames(QVector<DebugFrame> frames);
  DebugFrame at(int row) const;
  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

 private:
  QVector<DebugFrame> frames_;
};

class DebugVarModel : public QAbstractListModel {
  Q_OBJECT
 public:
  enum Roles { NameRole = Qt::UserRole + 1, ValueRole };
  explicit DebugVarModel(QObject* parent = nullptr);
  void setVars(QVector<DebugVar> vars);
  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

 private:
  QVector<DebugVar> vars_;
};

}  // namespace alg
