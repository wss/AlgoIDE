#include "ui/debug_models.h"

namespace alg {

DebugStackModel::DebugStackModel(QObject* parent) : QAbstractListModel(parent) {}

void DebugStackModel::setFrames(QVector<DebugFrame> frames) {
  beginResetModel();
  frames_ = std::move(frames);
  endResetModel();
}

DebugFrame DebugStackModel::at(int row) const {
  if (row < 0 || row >= frames_.size()) return {};
  return frames_.at(row);
}

int DebugStackModel::rowCount(const QModelIndex& parent) const {
  if (parent.isValid()) return 0;
  return frames_.size();
}

QVariant DebugStackModel::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() >= frames_.size()) return {};
  const DebugFrame& f = frames_.at(index.row());
  if (role == Qt::DisplayRole)
    return QStringLiteral("#%1  %2  %3:%4")
        .arg(f.level)
        .arg(f.func.isEmpty() ? QStringLiteral("??") : f.func)
        .arg(f.file)
        .arg(f.line);
  if (role == FuncRole) return f.func;
  if (role == FileRole) return f.file;
  if (role == LineRole) return f.line;
  if (role == LevelRole) return f.level;
  return {};
}

QHash<int, QByteArray> DebugStackModel::roleNames() const {
  return {{Qt::DisplayRole, "display"},
          {FuncRole, "func"},
          {FileRole, "file"},
          {LineRole, "line"},
          {LevelRole, "level"}};
}

DebugVarModel::DebugVarModel(QObject* parent) : QAbstractListModel(parent) {}

void DebugVarModel::setVars(QVector<DebugVar> vars) {
  beginResetModel();
  vars_ = std::move(vars);
  endResetModel();
}

int DebugVarModel::rowCount(const QModelIndex& parent) const {
  if (parent.isValid()) return 0;
  return vars_.size();
}

QVariant DebugVarModel::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() >= vars_.size()) return {};
  const DebugVar& v = vars_.at(index.row());
  if (role == Qt::DisplayRole)
    return v.name + QStringLiteral(" = ") + v.value;
  if (role == Qt::ToolTipRole)
    return v.name + QStringLiteral(" = ") + v.value;
  if (role == NameRole) return v.name;
  if (role == ValueRole) return v.value;
  return {};
}

QHash<int, QByteArray> DebugVarModel::roleNames() const {
  return {{Qt::DisplayRole, "display"}, {NameRole, "name"}, {ValueRole, "value"}};
}

}  // namespace alg
