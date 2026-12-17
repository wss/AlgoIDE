#include "ui/completion_popup.h"

#include <QCoreApplication>
#include <QListView>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include "ui/smooth_corners.h"
#include "ui/theme_palette.h"

namespace alg {

namespace {

QColor kindColor(const QString& kind) {
  if (kind == QLatin1String("snippet")) return theme::lineAccent();
  if (kind == QLatin1String("keyword")) return theme::syntaxKeyword();
  if (kind == QLatin1String("type")) return theme::syntaxType();
  if (kind == QLatin1String("function")) return theme::syntaxFunction();
  if (kind == QLatin1String("member")) return theme::syntaxString();
  if (kind == QLatin1String("constant")) return theme::syntaxConstant();
  return theme::text1();  // variable / 其他
}

// VS Code / VS 风格：左侧色块内单字母；右侧仅灰字，不再描边框。
QString kindGlyph(const QString& kind) {
  if (kind == QLatin1String("snippet")) return QStringLiteral("S");
  if (kind == QLatin1String("keyword")) return QStringLiteral("K");
  if (kind == QLatin1String("type")) return QStringLiteral("T");
  if (kind == QLatin1String("function")) return QStringLiteral("f");
  if (kind == QLatin1String("member")) return QStringLiteral("m");
  if (kind == QLatin1String("constant")) return QStringLiteral("C");
  if (kind == QLatin1String("variable")) return QStringLiteral("v");
  return QStringLiteral("·");
}

QString kindLabel(const QString& kind) {
  if (kind == QLatin1String("snippet")) return QStringLiteral("snippet");
  if (kind == QLatin1String("keyword")) return QStringLiteral("keyword");
  if (kind == QLatin1String("type")) return QStringLiteral("type");
  if (kind == QLatin1String("function")) return QStringLiteral("function");
  if (kind == QLatin1String("member")) return QStringLiteral("member");
  if (kind == QLatin1String("constant")) return QStringLiteral("constant");
  if (kind == QLatin1String("variable")) return QStringLiteral("variable");
  return kind;
}

}  // namespace

// ============================ CompletionListModel ============================

CompletionListModel::CompletionListModel(QObject* parent) : QAbstractListModel(parent) {}

void CompletionListModel::setCandidates(QVector<alg::editor::CompletionCandidate> candidates,
                                        int prefixLen) {
  beginResetModel();
  candidates_ = std::move(candidates);
  prefixLen_ = prefixLen;
  endResetModel();
}

int CompletionListModel::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : candidates_.size();
}

QVariant CompletionListModel::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() < 0 || index.row() >= candidates_.size()) return {};
  const alg::editor::CompletionCandidate& c = candidates_.at(index.row());
  switch (role) {
    case Qt::DisplayRole:
    case DisplayRole:
      return c.display;
    case TextRole:
      return c.text;
    case KindRole:
      return c.kind;
    case DetailRole:
      return c.detail;
    case PrefixLenRole:
      return prefixLen_ >= 0 ? prefixLen_ : 0;
    case CursorOffsetRole:
      return c.cursorOffset;
    default:
      return {};
  }
}

QString CompletionListModel::textAt(int row) const {
  if (row < 0 || row >= candidates_.size()) return {};
  return candidates_.at(row).text;
}

int CompletionListModel::cursorOffsetAt(int row) const {
  if (row < 0 || row >= candidates_.size()) return -1;
  return candidates_.at(row).cursorOffset;
}

// ============================ CompletionItemDelegate ============================

CompletionItemDelegate::CompletionItemDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

void CompletionItemDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                                   const QModelIndex& index) const {
  painter->save();
  painter->setRenderHint(QPainter::TextAntialiasing, true);

  if (option.state & QStyle::State_Selected) {
    painter->setPen(Qt::NoPen);
    painter->setBrush(theme::completionSelectedBg());
    painter->drawPath(ui::smoothRectanglePath(option.rect.adjusted(1, 1, -1, -1), 5));
  } else {
    painter->fillRect(option.rect, theme::bg1());
  }

  const QString display = index.data(CompletionListModel::DisplayRole).toString();
  const QString kind = index.data(CompletionListModel::KindRole).toString();
  const QString detail = index.data(CompletionListModel::DetailRole).toString();
  const int prefixLen = index.data(CompletionListModel::PrefixLenRole).toInt();
  const QColor kc = kindColor(kind);

  constexpr int kMargin = 8;
  constexpr int kGlyph = 16;
  constexpr int kGap = 8;

  // 左侧色块字母：与选中背景使用同一连续曲率几何。
  const int glyphY = option.rect.center().y() - kGlyph / 2;
  const QRect glyphRect(option.rect.left() + kMargin, glyphY, kGlyph, kGlyph);
  painter->setPen(Qt::NoPen);
  painter->setBrush(kc);
  painter->drawPath(ui::smoothRectanglePath(glyphRect, 3));
  QFont glyphFont(QStringLiteral("Segoe UI"));
  glyphFont.setPointSizeF(9.0);
  glyphFont.setBold(true);
  painter->setFont(glyphFont);
  painter->setPen(theme::isDark() ? QColor(0x0A, 0x0A, 0x0A) : QColor(0xFA, 0xFA, 0xF8));
  painter->drawText(glyphRect, Qt::AlignCenter, kindGlyph(kind));

  // 右侧次要信息：有 detail 优先；否则 kind 英文灰字（无描边框）
  QFont metaFont(QStringLiteral("Segoe UI"));
  metaFont.setPointSizeF(8.5);
  painter->setFont(metaFont);
  const QString meta = detail.isEmpty() ? kindLabel(kind) : detail;
  const int metaWidth = painter->fontMetrics().horizontalAdvance(meta);
  const QRect metaRect(option.rect.right() - kMargin - metaWidth, option.rect.top(), metaWidth,
                       option.rect.height());
  painter->setPen(theme::text2());
  painter->drawText(metaRect, Qt::AlignVCenter | Qt::AlignRight, meta);

  // 主文本：前缀加粗高亮
  QFont mono(QStringLiteral("Cascadia Mono"));
  mono.setStyleHint(QFont::Monospace);
  mono.setPointSizeF(10.5);
  QFont monoBold = mono;
  monoBold.setBold(true);

  const int textLeft = glyphRect.right() + kGap;
  const int textRight = metaRect.left() - kGap;
  const QRect textRect(textLeft, option.rect.top(), qMax(0, textRight - textLeft),
                       option.rect.height());
  painter->setFont(mono);
  const QString elided =
      painter->fontMetrics().elidedText(display, Qt::ElideRight, textRect.width());
  const int shownPrefix = qBound(0, qMin(prefixLen, elided.size()), elided.size());
  int x = textRect.left();
  if (shownPrefix > 0) {
    painter->setFont(monoBold);
    painter->setPen(theme::syntaxKeyword());
    const QString prefixPart = elided.left(shownPrefix);
    painter->drawText(QRect(x, textRect.top(), textRect.width(), textRect.height()),
                      Qt::AlignVCenter | Qt::AlignLeft, prefixPart);
    x += painter->fontMetrics().horizontalAdvance(prefixPart);
  }
  painter->setFont(mono);
  painter->setPen(theme::text0());
  painter->drawText(QRect(x, textRect.top(), textRect.right() - x, textRect.height()),
                    Qt::AlignVCenter | Qt::AlignLeft, elided.mid(shownPrefix));

  painter->restore();
}

QSize CompletionItemDelegate::sizeHint(const QStyleOptionViewItem& option,
                                       const QModelIndex& index) const {
  Q_UNUSED(option);
  Q_UNUSED(index);
  return QSize(220, 26);
}

// ============================ CompletionPopup ============================

CompletionPopup::CompletionPopup(QWidget* editor) : QWidget(editor) {
  setWindowFlags(Qt::Popup | Qt::FramelessWindowHint);
  setAttribute(Qt::WA_TranslucentBackground, true);
  setAttribute(Qt::WA_ShowWithoutActivating);
  setFocusPolicy(Qt::NoFocus);
  setMouseTracking(true);
  setObjectName(QStringLiteral("completionPopup"));

  model_ = new CompletionListModel(this);
  list_ = new QListView(this);
  list_->setObjectName(QStringLiteral("completionList"));
  list_->setModel(model_);
  list_->setItemDelegate(new CompletionItemDelegate(list_));
  list_->setFocusPolicy(Qt::NoFocus);
  list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  list_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  list_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  list_->setSelectionMode(QAbstractItemView::SingleSelection);
  list_->setUniformItemSizes(true);
  list_->setMouseTracking(true);
  list_->setFrameShape(QFrame::NoFrame);
  list_->setStyleSheet(QStringLiteral("QListView#completionList { background: transparent; }"));

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(2, 2, 2, 2);
  layout->addWidget(list_);

  connect(list_, &QListView::clicked, this, [this](const QModelIndex& index) {
    const QString text = model_->textAt(index.row());
    if (!text.isEmpty()) emit candidateAccepted(text);
  });
}

// 弹窗为无焦点 Popup；若平台把按键路由到弹窗（窗口激活差异），
// 转发回编辑器处理，保证"边输入边过滤"与 Enter/Tab/Esc 交互在真实运行时不失效。
bool CompletionPopup::event(QEvent* e) {
  if (e->type() == QEvent::KeyPress || e->type() == QEvent::KeyRelease) {
    if (QWidget* editor = parentWidget()) {
      QCoreApplication::sendEvent(editor, e);
      return true;
    }
  }
  return QWidget::event(e);
}

void CompletionPopup::setCandidates(const QVector<alg::editor::CompletionCandidate>& candidates,
                                    int prefixLen) {
  model_->setCandidates(candidates, prefixLen);
}

void CompletionPopup::selectFirst() {
  if (model_->rowCount() == 0) return;
  const QModelIndex idx = model_->index(0, 0);
  list_->setCurrentIndex(idx);
  list_->scrollToTop();
}

void CompletionPopup::selectNext(int delta) {
  if (model_->rowCount() == 0) return;
  int row = list_->currentIndex().row();
  row = (row + delta + model_->rowCount()) % model_->rowCount();
  const QModelIndex idx = model_->index(row, 0);
  list_->setCurrentIndex(idx);
  list_->scrollTo(idx);
}

QString CompletionPopup::currentText() const {
  return model_->textAt(list_->currentIndex().row());
}

int CompletionPopup::currentCursorOffset() const {
  return model_->cursorOffsetAt(list_->currentIndex().row());
}

bool CompletionPopup::hasCandidates() const {
  return model_->rowCount() > 0;
}

int CompletionPopup::visibleRows() const {
  const int rows = model_->rowCount();
  return qBound(1, rows, 8);  // 最多 8 行，neovim 风格紧凑菜单
}

void CompletionPopup::refreshTheme() {
  if (auto* style = list_->style()) {
    style->unpolish(list_);
    style->polish(list_);
  }
  list_->viewport()->update();
  update();
}

void CompletionPopup::paintEvent(QPaintEvent* event) {
  Q_UNUSED(event);
  QPainter painter(this);
  ui::paintSmoothSurface(&painter, rect(), 8, theme::bg1(), theme::completionBorder());
}

void CompletionPopup::hideEvent(QHideEvent* event) {
  QWidget::hideEvent(event);
  model_->setCandidates({});
}

}  // namespace alg
