#pragma once

#include <QStyledItemDelegate>

// 题目条目自绘（TDD 6.12.5 MVD：Delegate 层）。
// 布局（瑞士风网格）：[难度色块] [题号] [标题] ---- [标签]
// 选中行：左缘强调色竖条；所有文本从 Model 角色取值，本类不感知数据源。

class QAbstractItemView;
class QHelpEvent;

namespace alg {

class ProblemItemDelegate : public QStyledItemDelegate {
  Q_OBJECT
 public:
  explicit ProblemItemDelegate(QObject* parent = nullptr);

  void paint(QPainter* painter, const QStyleOptionViewItem& option,
             const QModelIndex& index) const override;
  QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
  // 悬停 tooltip：完整标题 + 标签（列表内截断，悬停可读全文）
  bool helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option,
                 const QModelIndex& index) override;
};

}  // namespace alg
