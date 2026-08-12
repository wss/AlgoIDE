#include "ui/problem_item_delegate.h"

#include <QAbstractItemView>
#include <QFontMetrics>
#include <QHelpEvent>
#include <QPainter>
#include <QToolTip>

#include "ui/problem_list_model.h"
#include "ui/theme_palette.h"

namespace alg {

namespace {
constexpr int kRowHeight = 44;  // 瑞士式：统一行高，网格对齐
constexpr int kLeftMargin = 14;
constexpr int kDotSize = 8;  // 难度色块
constexpr int kDotGap = 10;
constexpr int kIdWidth = 40;    // 题号列宽
constexpr int kAccentBar = 3;   // 选中竖条
constexpr int kPaddingRight = 12;
constexpr int kMaxTagWidth = 150;  // 标签列最大宽度（超出省略）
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

  const QFontMetrics fm(option.font);

  // 标签（弱化色，右对齐；宽度按实际文本自适应并封顶，避免挤占标题）
  const QStringList tags = index.data(ProblemListModel::TagsRole).toStringList();
  int tagWidth = 0;
  QString tagText;
  if (!tags.isEmpty()) {
    tagText = tags.mid(0, 3).join(QStringLiteral(" · "));
    tagWidth = qMin(kMaxTagWidth, fm.horizontalAdvance(tagText) + 8);
  }

  // 标题（主色；选中/普通一致使用主题主色，不再硬编码 Qt::white；过长省略号截断）
  const QString title = index.data(ProblemListModel::TitleRole).toString();
  painter->setPen(theme::text0());
  painter->setFont(option.font);
  const int titleAvail = qMax(20, r.right() - xAfterId - tagWidth - 8);
  const QString elidedTitle = fm.elidedText(title, Qt::ElideRight, titleAvail);
  painter->drawText(QRect(xAfterId, r.top(), titleAvail, r.height()),
                    Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, elidedTitle);

  if (tagWidth) {
    painter->setPen(theme::text2());
    const QString elidedTags = fm.elidedText(tagText, Qt::ElideRight, tagWidth);
    painter->drawText(QRect(r.right() - tagWidth, r.top(), tagWidth, r.height()),
                      Qt::AlignVCenter | Qt::AlignRight | Qt::TextSingleLine, elidedTags);
  }

  painter->restore();
}

bool ProblemItemDelegate::helpEvent(QHelpEvent* event, QAbstractItemView* view,
                                    const QStyleOptionViewItem& option,
                                    const QModelIndex& index) {
  // 截断的标题/标签在 tooltip 中显示完整内容（审计项：无 tooltip）
  if (event->type() == QEvent::ToolTip) {
    const QString title = index.data(ProblemListModel::TitleRole).toString();
    const QStringList tags = index.data(ProblemListModel::TagsRole).toStringList();
    QString tooltip = title;
    if (!tags.isEmpty()) tooltip += QStringLiteral("\n") + tags.join(QStringLiteral(" · "));
    QToolTip::showText(event->globalPos(), tooltip, view);
    return true;
  }
  return QStyledItemDelegate::helpEvent(event, view, option, index);
}

}  // namespace alg
