#include "ui/debug_panel.h"

#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPainter>
#include <QPushButton>
#include <QStyledItemDelegate>
#include <QTextOption>
#include <QVBoxLayout>

#include "ui/debug_models.h"

namespace alg {

namespace {

class WrapVarDelegate : public QStyledItemDelegate {
 public:
  using QStyledItemDelegate::QStyledItemDelegate;
  QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override {
    const QString text = index.data(Qt::DisplayRole).toString();
    const int width = option.widget ? qMax(80, option.widget->width() - 20) : 240;
    const QFontMetrics fm(option.font);
    const QRect bound =
        fm.boundingRect(QRect(0, 0, width, 4000), Qt::TextWordWrap, text);
    return QSize(width, qMax(option.fontMetrics.height() + 6, bound.height() + 8));
  }
  void paint(QPainter* painter, const QStyleOptionViewItem& option,
             const QModelIndex& index) const override {
    painter->save();
    if (option.state & QStyle::State_Selected)
      painter->fillRect(option.rect, option.palette.highlight());
    painter->setPen((option.state & QStyle::State_Selected) ? option.palette.highlightedText().color()
                                                            : option.palette.text().color());
    painter->setFont(option.font);
    QTextOption to;
    to.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    painter->drawText(option.rect.adjusted(6, 3, -6, -3), index.data().toString(), to);
    painter->restore();
  }
};

}  // namespace

DebugPanel::DebugPanel(QWidget* parent) : QWidget(parent) {
  setMinimumHeight(0);
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(8, 6, 8, 6);

  auto* bar = new QHBoxLayout;
  startBtn_ = new QPushButton(tr("开始调试"), this);
  contBtn_ = new QPushButton(tr("继续"), this);
  pauseBtn_ = new QPushButton(tr("暂停"), this);
  stopBtn_ = new QPushButton(tr("停止"), this);
  overBtn_ = new QPushButton(tr("单步"), this);
  intoBtn_ = new QPushButton(tr("步入"), this);
  outBtn_ = new QPushButton(tr("步出"), this);
  bar->addWidget(startBtn_);
  bar->addWidget(contBtn_);
  bar->addWidget(pauseBtn_);
  bar->addWidget(overBtn_);
  bar->addWidget(intoBtn_);
  bar->addWidget(outBtn_);
  bar->addWidget(stopBtn_);
  bar->addStretch();
  layout->addLayout(bar);

  status_ = new QLabel(tr("在行号栏点击设置断点，然后开始调试。"), this);
  layout->addWidget(status_);

  auto* lists = new QHBoxLayout;
  auto addList = [&](const QString& title, QListView** view) {
    auto* col = new QVBoxLayout;
    col->addWidget(new QLabel(title, this));
    *view = new QListView(this);
    (*view)->setMinimumHeight(0);
    col->addWidget(*view, 1);
    lists->addLayout(col, 1);
  };
  addList(tr("调用栈"), &stackView_);
  addList(tr("局部变量"), &localsView_);
  addList(tr("监视"), &watchView_);
  layout->addLayout(lists, 1);

  auto* watchRow = new QHBoxLayout;
  watchEdit_ = new QLineEdit(this);
  watchEdit_->setPlaceholderText(tr("监视表达式，如 nums.size()"));
  auto* addWatch = new QPushButton(tr("添加监视"), this);
  watchRow->addWidget(watchEdit_, 1);
  watchRow->addWidget(addWatch);
  layout->addLayout(watchRow);

  stackModel_ = new DebugStackModel(this);
  localsModel_ = new DebugVarModel(this);
  watchModel_ = new DebugVarModel(this);
  stackView_->setModel(stackModel_);
  localsView_->setModel(localsModel_);
  watchView_->setModel(watchModel_);
  localsView_->setItemDelegate(new WrapVarDelegate(localsView_));
  watchView_->setItemDelegate(new WrapVarDelegate(watchView_));
  localsView_->setUniformItemSizes(false);
  watchView_->setUniformItemSizes(false);
  localsView_->setTextElideMode(Qt::ElideNone);
  watchView_->setTextElideMode(Qt::ElideNone);

  connect(startBtn_, &QPushButton::clicked, this, &DebugPanel::startRequested);
  connect(contBtn_, &QPushButton::clicked, this, &DebugPanel::continueRequested);
  connect(pauseBtn_, &QPushButton::clicked, this, &DebugPanel::pauseRequested);
  connect(stopBtn_, &QPushButton::clicked, this, &DebugPanel::stopRequested);
  connect(overBtn_, &QPushButton::clicked, this, &DebugPanel::stepOverRequested);
  connect(intoBtn_, &QPushButton::clicked, this, &DebugPanel::stepIntoRequested);
  connect(outBtn_, &QPushButton::clicked, this, &DebugPanel::stepOutRequested);
  connect(addWatch, &QPushButton::clicked, this, [this]() {
    emit watchAdded(watchEdit_->text());
    watchEdit_->clear();
  });
  connect(stackView_, &QListView::clicked, this, [this](const QModelIndex& idx) {
    emit frameSelected(stackModel_->at(idx.row()).level);
  });
  connect(watchView_, &QListView::doubleClicked, this, [this](const QModelIndex& idx) {
    emit watchRemoved(idx.row());
  });
  refreshButtons(DebugState::Idle);
}

void DebugPanel::setState(DebugState state) {
  refreshButtons(state);
}

void DebugPanel::setStack(const QVector<DebugFrame>& frames) {
  stackModel_->setFrames(frames);
}

void DebugPanel::setLocals(const QVector<DebugVar>& vars) {
  localsModel_->setVars(vars);
}

void DebugPanel::setWatches(const QVector<DebugVar>& vars) {
  watchModel_->setVars(vars);
}

void DebugPanel::setStatusText(const QString& text) {
  status_->setText(text);
}

void DebugPanel::refreshButtons(DebugState state) {
  const bool idle = state == DebugState::Idle;
  const bool running = state == DebugState::Running;
  const bool stopped = state == DebugState::Stopped;
  startBtn_->setEnabled(idle);
  stopBtn_->setEnabled(!idle);
  pauseBtn_->setEnabled(running);
  contBtn_->setEnabled(stopped);
  overBtn_->setEnabled(stopped);
  intoBtn_->setEnabled(stopped);
  outBtn_->setEnabled(stopped);
  if (idle) status_->setText(tr("在行号栏点击设置断点，然后开始调试。"));
  else if (state == DebugState::Starting) status_->setText(tr("正在启动 gdb…"));
  else if (running) status_->setText(tr("运行中"));
}

}  // namespace alg
