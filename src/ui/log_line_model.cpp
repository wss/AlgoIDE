#include "ui/log_line_model.h"

#include <algorithm>

#include "ui/theme_palette.h"

namespace alg {

LogLineModel::LogLineModel(QObject* parent) : LogLineModel(5000, parent) {}

LogLineModel::LogLineModel(int maxLines, QObject* parent)
    : QAbstractListModel(parent), maxLines_(std::max(1, maxLines)) {}

QColor LogLineModel::colorForLine(const QString& line) {
  if (line.contains(QStringLiteral("[error]")) || line.contains(QStringLiteral("[critical]")))
    return theme::hard();
  if (line.contains(QStringLiteral("[warning]"))) return theme::medium();
  if (line.contains(QStringLiteral("[info]"))) return theme::easy();
  if (line.contains(QStringLiteral("[debug]")) || line.contains(QStringLiteral("[trace]")))
    return theme::text2();
  return theme::text0();
}

void LogLineModel::appendLine(const QString& line) {
  appendLines(QStringList{line});
}

void LogLineModel::appendLines(const QStringList& incoming) {
  if (incoming.isEmpty()) return;

  QStringList add = incoming;
  if (add.size() > maxLines_) add = add.mid(add.size() - maxLines_);

  const int overflow = lines_.size() + add.size() - maxLines_;
  if (overflow > 0) {
    const int removeCount = std::min(overflow, static_cast<int>(lines_.size()));
    beginRemoveRows(QModelIndex(), 0, removeCount - 1);
    lines_.erase(lines_.begin(), lines_.begin() + removeCount);
    endRemoveRows();
  }

  const int first = lines_.size();
  beginInsertRows(QModelIndex(), first, first + add.size() - 1);
  for (const QString& line : add) lines_.push_back(line);
  endInsertRows();
}

void LogLineModel::clear() {
  if (lines_.isEmpty()) return;
  beginResetModel();
  lines_.clear();
  endResetModel();
}

void LogLineModel::refreshTheme() {
  if (lines_.isEmpty()) return;
  emit dataChanged(index(0, 0), index(lines_.size() - 1, 0), {ColorRole});
}

int LogLineModel::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : lines_.size();
}

QVariant LogLineModel::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() < 0 || index.row() >= lines_.size()) return {};
  const QString& line = lines_.at(index.row());
  switch (role) {
    case Qt::DisplayRole:
    case TextRole:
      return line;
    case ColorRole:
      return colorForLine(line);
    default:
      return {};
  }
}

QHash<int, QByteArray> LogLineModel::roleNames() const {
  return {
      {TextRole, "lineText"},
      {ColorRole, "lineColor"},
  };
}

}  // namespace alg
