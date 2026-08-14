#include "ui/completion_popup.h"

#include <QCoreApplication>
#include <QListView>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include "ui/theme_palette.h"

namespace alg {

namespace {

QColor kindColor(const QString& kind) {
  if (kind == QLatin1String("keyword")) return theme::syntaxKeyword();
  if (kind == QLatin1String("type")) return theme::syntaxType();
  if (kind == QLatin1String("function")) return theme::syntaxFunction();
  if (kind == QLatin1String("member")) return theme::syntaxString();
  if (kind == QLatin1String("constant")) return theme::syntaxConstant();
  return theme::text1();  // variable / 其他
}

QString kindLabel(const QString& kind) {
  if (kind == QLatin1String("keyword")) return QStringLiteral("关键字");
  if (kind == QLatin1String("type")) return QStringLiteral("类型");
  if (kind == QLatin1String("function")) return QStringLiteral("函数");
  if (kind == QLatin1String("member")) return QStringLiteral("成员");
  if (kind == QLatin1String("constant")) return QStringLiteral("常量");
  if (kind == QLatin1String("variable")) return QStringLiteral("变量");
  return kind;
}

}  // namespace

// ============================ CompletionListModel ============================

CompletionListModel::CompletionListModel(QObject* parent) : QAbstractListModel(parent) {}

void CompletionListModel::setCandidates(QVector<alg::editor::CompletionCandidate> candidates) {
  beginResetModel();
  candidates_ = std::move(candidates);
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
    default:
      return {};
  }
}

QString CompletionListModel::textAt(int row) const {
  if (row < 0 || row >= candidates_.size()) return {};
  return candidates_.at(row).text;
}

// ============================ CompletionItemDelegate ============================

CompletionItemDelegate::CompletionItemDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

void CompletionItemDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                                   const QModelIndex& index) const {
  painter->save();
  painter->setRenderHint(QPainter::Antialiasing, false);

  // 背景（选中态）
  if (option.state & QStyle::State_Selected) {
    painter->fillRect(option.rect, theme::completionSelectedBg());
  } else {
    painter->fillRect(option.rect, theme::bg1());
  }

  const QString display = index.data(CompletionListModel::DisplayRole).toString();
  const QString kind = index.data(CompletionListModel::KindRole).toString();
  const QString detail = index.data(CompletionListModel::DetailRole).toString();

  QFont mono(QStringLiteral("Cascadia Mono"));
  mono.setStyleHint(QFont::Monospace);
  mono.setPointSizeF(10.5);

  const int margin = 8;
  const int spacing = 10;

  // kind 徽标（语义色小方块）
  QFont kindFont(QStringLiteral("Segoe UI"));
  kindFont.setPointSizeF(8.5);
  painter->setFont(kindFont);
  const QString kindText = kindLabel(kind);
  const int kindWidth = painter->fontMetrics().horizontalAdvance(kindText) + 14;
  const QRect kindRect(option.rect.right() - kindWidth - margin, option.rect.top(),
                       kindWidth, option.rect.height());
  const QColor kc = kindColor(kind);
  painter->setPen(kc);
  painter->drawText(kindRect, Qt::AlignVCenter | Qt::AlignRight, kindText);
  painter->setPen(kc);
  painter->drawRect(kindRect.adjusted(0, 8, 0, -8));

  // 文本
  painter->setFont(mono);
  painter->setPen(theme::text0());
  const QRect textRect(option.rect.left() + margin + 4, option.rect.top(),
                       option.rect.width() - kindWidth - margin * 2 - spacing,
                       option.rect.height());
  painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
                    painter->fontMetrics().elidedText(display, Qt::ElideRight,
                                                      textRect.width()));

  // detail 灰字（右侧）
  if (!detail.isEmpty()) {
    QFont detailFont(QStringLiteral("Segoe UI"));
    detailFont.setPointSizeF(8.5);
    painter->setFont(detailFont);
    painter->setPen(theme::text2());
    const int detailWidth = painter->fontMetrics().horizontalAdvance(detail);
    const QRect detailRect(kindRect.left() - detailWidth - spacing, option.rect.top(),
                           detailWidth, option.rect.height());
    painter->drawText(detailRect, Qt::AlignVCenter | Qt::AlignRight, detail);
  }

  painter->restore();
}

QSize CompletionItemDelegate::sizeHint(const QStyleOptionViewItem& option,
                                       const QModelIndex& index) const {
  Q_UNUSED(option);
  Q_UNUSED(index);
  return QSize(120, 24);
}

// ============================ CompletionPopup ============================

CompletionPopup::CompletionPopup(QWidget* editor) : QWidget(editor) {
  setWindowFlags(Qt::Popup | Qt::FramelessWindowHint);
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

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(1, 1, 1, 1);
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

void CompletionPopup::setCandidates(const QVector<alg::editor::CompletionCandidate>& candidates) {
  model_->setCandidates(candidates);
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
  painter.fillRect(rect(), theme::bg1());
  painter.setPen(theme::completionBorder());
  painter.drawRect(rect().adjusted(0, 0, -1, -1));
}

void CompletionPopup::hideEvent(QHideEvent* event) {
  QWidget::hideEvent(event);
  model_->setCandidates({});
}

}  // namespace alg
