#include "ui/problem_item_delegate.h"

#include <QFontMetrics>
#include <QPainter>

#include "ui/problem_list_model.h"
#include "ui/theme_palette.h"

namespace alg {

namespace {
constexpr int kRowHeight = 44;  // 瑞士式：统一行高，网格对齐
constexpr int kLeftMargin = 14;
constexpr int kDotSize = 8;  // 难度色块
constexpr int kDotGap = 10;
constexpr int kIdWidth = 40;   // 题号列宽
constexpr int kAccentBar = 3;  // 选中竖条
constexpr int kPaddingRight = 12;
}  // namespace

ProblemItemDelegate::ProblemItemDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

QSize ProblemItemDelegate::sizeHint(const QStyleOptionViewItem& option,
                                    const QModelIndex& index) const {
  Q_UNUSED(option);
  Q_UNUSED(index);
  return QSize(0, kRowHeight);
}

void ProblemItemDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                                const QModelIndex& index) const {
  painter->save();
  painter->setRenderHint(QPainter::Antialiasing);

  const bool selected = option.state & QStyle::State_Selected;
  const bool hovered = option.state & QStyle::State_MouseOver;

  // 行背景：选中 > 悬停 > 默认
  const QColor bg = selected ? theme::bg3() : (hovered ? theme::bg2() : theme::bg1());
  painter->fillRect(option.rect, bg);

  // 选中行：左缘强调色竖条（瑞士风格强调锚点）
  if (selected) {
    painter->fillRect(
        QRect(option.rect.left(), option.rect.top(), kAccentBar, option.rect.height()),
        theme::accent());
  }

  const QRect r = option.rect.adjusted(kLeftMargin, 0, -kPaddingRight, 0);
  const int midY = r.top() + r.height() / 2;

  // 难度色块
  const QString difficulty = index.data(ProblemListModel::DifficultyRole).toString();
  const QColor dColor = theme::difficultyColor(difficulty);
  painter->setPen(Qt::NoPen);
  painter->setBrush(dColor);
  painter->drawEllipse(QPointF(r.left() + kDotSize / 2.0, midY), kDotSize / 2.0, kDotSize / 2.0);
  const int xAfterDot = r.left() + kDotSize + kDotGap;

  // 题号（等宽、次级色）
  const QString frontendId = index.data(ProblemListModel::FrontendIdRole).toString();
  QRect idRect(xAfterDot, r.top(), kIdWidth, r.height());
  painter->setPen(theme::text1());
  painter->drawText(idRect, Qt::AlignVCenter | Qt::AlignLeft, frontendId);
  const int xAfterId = idRect.right() + 8;

  // 标题（主色；选中时高亮）
  const QString title = index.data(ProblemListModel::TitleRole).toString();
  painter->setPen(selected ? Qt::white : theme::text0());
  const QFont titleFont = option.font;
  painter->setFont(titleFont);
  painter->drawText(QRect(xAfterId, r.top(), r.right() - xAfterId - 40, r.height()),
                    Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, title);

  // 标签（弱化色，右对齐）
  const QStringList tags = index.data(ProblemListModel::TagsRole).toStringList();
  if (!tags.isEmpty()) {
    painter->setPen(theme::text2());
    const QFont tagsFont = option.font;
    painter->setFont(tagsFont);
    const QString tagText = tags.mid(0, 3).join(" · ");
    painter->drawText(QRect(r.right() - 140, r.top(), 140, r.height()),
                      Qt::AlignVCenter | Qt::AlignRight | Qt::TextSingleLine, tagText);
  }

  painter->restore();
}

}  // namespace alg
