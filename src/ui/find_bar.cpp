#include "ui/find_bar.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

#include "ui/smooth_widgets.h"

namespace alg {

FindBar::FindBar(QWidget* parent) : QWidget(parent) {
  setObjectName(QStringLiteral("findBar"));
  hide();

  auto* layout = new QHBoxLayout(this);
  layout->setContentsMargins(6, 4, 6, 4);
  layout->setSpacing(6);

  findEdit_ = new SmoothLineEdit(this);
  findEdit_->setPlaceholderText(tr("查找…"));
  findEdit_->setMinimumWidth(180);
  layout->addWidget(findEdit_);

  replaceEdit_ = new SmoothLineEdit(this);
  replaceEdit_->setPlaceholderText(tr("替换为…"));
  replaceEdit_->setMinimumWidth(160);
  layout->addWidget(replaceEdit_);

  caseCheck_ = new QCheckBox(tr("Aa"), this);
  caseCheck_->setToolTip(tr("区分大小写"));
  layout->addWidget(caseCheck_);

  wholeWordCheck_ = new QCheckBox(tr("全词"), this);
  wholeWordCheck_->setToolTip(tr("全词匹配（仅命中完整单词）"));
  layout->addWidget(wholeWordCheck_);

  prevButton_ = new SmoothButton(tr("上一个"), this);
  nextButton_ = new SmoothButton(tr("下一个"), this);
  replaceButton_ = new SmoothButton(tr("替换"), this);
  replaceAllButton_ = new SmoothButton(tr("全部替换"), this);
  closeButton_ = new SmoothButton(tr("✕"), this);
  closeButton_->setFlat(true);
  closeButton_->setFixedWidth(26);
  layout->addWidget(prevButton_);
  layout->addWidget(nextButton_);
  layout->addWidget(replaceButton_);
  layout->addWidget(replaceAllButton_);

  statusLabel_ = new QLabel(this);
  layout->addWidget(statusLabel_);
  layout->addStretch(1);
  layout->addWidget(closeButton_);

  connect(nextButton_, &QPushButton::clicked, this, [this]() {
    emit findRequested(findEdit_->text(), caseCheck_->isChecked(), wholeWordCheck_->isChecked(),
                       true);
  });
  connect(prevButton_, &QPushButton::clicked, this, [this]() {
    emit findRequested(findEdit_->text(), caseCheck_->isChecked(), wholeWordCheck_->isChecked(),
                       false);
  });
  connect(findEdit_, &QLineEdit::returnPressed, nextButton_, &QPushButton::click);
  connect(replaceButton_, &QPushButton::clicked, this, [this]() {
    emit replaceCurrentRequested(findEdit_->text(), replaceEdit_->text(), caseCheck_->isChecked(),
                                 wholeWordCheck_->isChecked());
  });
  connect(replaceAllButton_, &QPushButton::clicked, this, [this]() {
    emit replaceAllRequested(findEdit_->text(), replaceEdit_->text(), caseCheck_->isChecked(),
                             wholeWordCheck_->isChecked());
  });
  connect(closeButton_, &QPushButton::clicked, this, &FindBar::close);

  // 替换输入框回车 = 执行一次替换
  connect(replaceEdit_, &QLineEdit::returnPressed, replaceButton_, &QPushButton::click);
}

void FindBar::open(bool replaceMode) {
  replaceEdit_->setVisible(replaceMode);
  replaceButton_->setVisible(replaceMode);
  replaceAllButton_->setVisible(replaceMode);
  statusLabel_->clear();
  show();
  findEdit_->setFocus();
  findEdit_->selectAll();
}

void FindBar::close() {
  hide();
  emit closeRequested();
}

void FindBar::setMatchStatus(int current, int total) {
  statusLabel_->setText(current > 0 ? tr("%1 / %2").arg(current).arg(total) : tr("无匹配"));
}

void FindBar::keyPressEvent(QKeyEvent* event) {
  if (event->key() == Qt::Key_Escape) {
    close();
    event->accept();
    return;
  }
  if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
    if (event->modifiers() & Qt::ShiftModifier) {
      emit findRequested(findEdit_->text(), caseCheck_->isChecked(), wholeWordCheck_->isChecked(),
                         false);
    } else {
      emit findRequested(findEdit_->text(), caseCheck_->isChecked(), wholeWordCheck_->isChecked(),
                         true);
    }
    event->accept();
    return;
  }
  QWidget::keyPressEvent(event);
}

}  // namespace alg
