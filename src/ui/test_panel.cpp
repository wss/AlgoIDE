#include "ui/test_panel.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QListView>
#include <QPushButton>
#include <QVBoxLayout>

#include "ui/test_result_list_model.h"
#include "ui/theme_palette.h"

namespace alg {

TestPanel::TestPanel(QWidget* parent) : QWidget(parent) {
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(6, 4, 6, 4);

  auto* buttonRow = new QHBoxLayout;
  runButton_ = new QPushButton(tr("运行全部用例"), this);
  buttonRow->addWidget(runButton_);
  summaryLabel_ = new QLabel(tr("尚未运行"), this);
  summaryLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::text1().name()));
  summaryLabel_->setToolTip(tr("选择左侧题目后点击“运行全部用例”执行用例比对"));
  buttonRow->addWidget(summaryLabel_);
  buttonRow->addStretch(1);
  layout->addLayout(buttonRow);

  model_ = new TestResultListModel(this);
  listView_ = new QListView(this);
  listView_->setObjectName(QStringLiteral("testList"));
  listView_->setModel(model_);
  layout->addWidget(listView_, 1);

  connect(runButton_, &QPushButton::clicked, this, [this]() { emit testRequested(); });
}

void TestPanel::setResults(QVector<TestResult> results) {
  model_->setResults(results);
  int passed = 0;
  for (const auto& r : results)
    if (r.passed) ++passed;
  summaryLabel_->setText(tr("%1 / %2 通过").arg(passed).arg(results.size()));
  summaryLabel_->setToolTip(
      tr("通过 %1 / 共 %2 个用例").arg(passed).arg(results.size()));
}

void TestPanel::setCaseCount(int count) {
  if (count > 0) {
    summaryLabel_->setText(tr("共 %1 个用例").arg(count));
    summaryLabel_->setToolTip(tr("点击“运行全部用例”执行用例比对"));
  } else {
    summaryLabel_->setText(tr("暂无可用用例"));
  }
}

int TestPanel::passedCount() const {
  int passed = 0;
  for (int i = 0; i < model_->rowCount(); ++i)
    if (model_->data(model_->index(i), TestResultListModel::PassedRole).toBool()) ++passed;
  return passed;
}

}  // namespace alg
