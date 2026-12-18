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
constexpr int kRowHeight = 40;
constexpr int kLeftMargin = 12;
constexpr int kDotSize = 6;
constexpr int kDotGap = 10;
constexpr int kIdWidth = 40;
constexpr int kAccentBar = 2;
constexpr int kPaddingRight = 12;
constexpr int kStatusColWidth = 24;
constexpr int kDifficultyColWidth = 40;
constexpr int kVipColWidth = 30;

QString localizedDifficulty(const QString& difficulty) {
  const QString value = difficulty.toLower();
  if (value == QLatin1String("easy")) return QStringLiteral("简单");
  if (value == QLatin1String("medium")) return QStringLiteral("中等");
  if (value == QLatin1String("hard")) return QStringLiteral("困难");
  return {};
}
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

  // 行背景：选中 > 悬停 > 默认（选中仅抬升一级，主强调靠左条）
  const QColor bg = selected ? theme::bg2() : (hovered ? theme::bg2() : theme::bg1());
  painter->fillRect(option.rect, bg);

  // 选中行：左缘 lineAccent 竖条
  if (selected) {
    painter->fillRect(
        QRect(option.rect.left(), option.rect.top(), kAccentBar, option.rect.height()),
        theme::lineAccent());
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

  // 标题（主色；cn 站点展示中文标题，见 TranslatedTitleRole；过长省略号截断）。
  // 右侧预留固定小列宽绘制 ✅ 已做标记（原标签列已移除，标签仅 tooltip 展示）。
  const QString title = index.data(ProblemListModel::TranslatedTitleRole).toString();
  painter->setPen(theme::text0());
  painter->setFont(option.font);
  const int titleAvail =
      qMax(20, r.right() - xAfterId - kStatusColWidth - kDifficultyColWidth - kVipColWidth - 16);
  const QString elidedTitle = fm.elidedText(title, Qt::ElideRight, titleAvail);
  painter->drawText(QRect(xAfterId, r.top(), titleAvail, r.height()),
                    Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, elidedTitle);

  const int difficultyX = r.right() - kStatusColWidth - kDifficultyColWidth;
  if (index.data(ProblemListModel::PaidOnlyRole).toBool()) {
    QFont vipFont = option.font;
    vipFont.setBold(true);
    painter->setFont(vipFont);
    painter->setPen(theme::medium());
    painter->drawText(QRect(difficultyX - kVipColWidth, r.top(), kVipColWidth, r.height()),
                      Qt::AlignVCenter | Qt::AlignHCenter, QStringLiteral("VIP"));
    painter->setFont(option.font);
  }
  painter->setPen(dColor);
  painter->drawText(QRect(difficultyX, r.top(), kDifficultyColWidth, r.height()),
                    Qt::AlignVCenter | Qt::AlignRight, localizedDifficulty(difficulty));

  // 右侧 ✅ 已做标记：status=="AC" 时右对齐绘制；当前字体缺该字形则回退 "✓"（U+2713）。
  const QString status = index.data(ProblemListModel::StatusRole).toString();
  if (status == QLatin1String("AC")) {
    QString mark = QStringLiteral("\u2705");                      // ✅
    if (!fm.inFontUcs4(0x2705)) mark = QStringLiteral("\u2713");  // ✓ 回退
    painter->setPen(theme::easy());
    painter->drawText(QRect(r.right() - kStatusColWidth, r.top(), kStatusColWidth, r.height()),
                      Qt::AlignVCenter | Qt::AlignRight, mark);
  }

  painter->restore();
}

bool ProblemItemDelegate::helpEvent(QHelpEvent* event, QAbstractItemView* view,
                                    const QStyleOptionViewItem& option, const QModelIndex& index) {
  // 截断的标题/标签在 tooltip 中显示完整内容（审计项：无 tooltip）
  if (event->type() == QEvent::ToolTip) {
    const QString title = index.data(ProblemListModel::TranslatedTitleRole).toString();
    const QStringList tags = index.data(ProblemListModel::TagsRole).toStringList();
    QString tooltip = title;
    if (!tags.isEmpty()) tooltip += QStringLiteral("\n") + tags.join(QStringLiteral(" · "));
    QToolTip::showText(event->globalPos(), tooltip, view);
    return true;
  }
  return QStyledItemDelegate::helpEvent(event, view, option, index);
}

}  // namespace alg
