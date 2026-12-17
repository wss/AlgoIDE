#pragma once

#include <QAbstractListModel>
#include <QColor>
#include <QString>
#include <QStringList>
#include <QVector>

// 日志行 Model（P2a）：供 QML ListView 绑定；INFO/WARN/ERROR/DEBUG/TRACE 整行分级着色；
// 显示上限防膨胀。

namespace alg {

class LogLineModel : public QAbstractListModel {
  Q_OBJECT

 public:
  enum Roles {
    TextRole = Qt::UserRole + 1,
    ColorRole,
  };

  explicit LogLineModel(QObject* parent = nullptr);
  explicit LogLineModel(int maxLines, QObject* parent = nullptr);

  void appendLine(const QString& line);
  void appendLines(const QStringList& lines);
  void clear();
  void refreshTheme();
  int maxLines() const { return maxLines_; }

  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  static QColor colorForLine(const QString& line);

 private:
  QVector<QString> lines_;
  int maxLines_ = 5000;
};

}  // namespace alg
