#include "ui/case_edit_dialog.h"

#include <QDialogButtonBox>
#include <QFont>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace alg {

CaseEditDialog::CaseEditDialog(QWidget* parent) : QDialog(parent) {
  setWindowTitle(tr("编辑用例"));
  resize(520, 380);

  auto* layout = new QVBoxLayout(this);

  auto* inputLabel = new QLabel(tr("输入（与题目示例格式一致）"), this);
  layout->addWidget(inputLabel);
  inputEdit_ = new QPlainTextEdit(this);
  inputEdit_->setFont(QFont(QStringLiteral("Consolas"), 10));
  inputEdit_->setPlaceholderText(tr("nums = [2,7,11,15]\ntarget = 9"));
  layout->addWidget(inputEdit_, 1);

  auto* outputLabel = new QLabel(tr("期望输出"), this);
  layout->addWidget(outputLabel);
  outputEdit_ = new QPlainTextEdit(this);
  outputEdit_->setFont(QFont(QStringLiteral("Consolas"), 10));
  outputEdit_->setPlaceholderText(tr("[0,1]"));
  layout->addWidget(outputEdit_, 1);

  auto* buttons =
      new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  if (auto* ok = buttons->button(QDialogButtonBox::Ok)) ok->setText(tr("确定"));
  if (auto* cancel = buttons->button(QDialogButtonBox::Cancel)) cancel->setText(tr("取消"));
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  layout->addWidget(buttons);
}

void CaseEditDialog::setCase(const TestCase& c) {
  source_ = c;
  inputEdit_->setPlainText(c.input);
  outputEdit_->setPlainText(c.expectedOutput);
}

TestCase CaseEditDialog::resultCase() const {
  TestCase c = source_;
  c.input = inputEdit_->toPlainText();
  c.expectedOutput = outputEdit_->toPlainText();
  return c;
}

}  // namespace alg
