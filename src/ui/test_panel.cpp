#include "ui/test_panel.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QListView>
#include <QMessageBox>
#include <QPushButton>
#include <QSplitter>
#include <QVBoxLayout>

#include "ui/case_edit_dialog.h"
#include "ui/case_list_model.h"
#include "ui/test_result_list_model.h"
#include "ui/theme_palette.h"

namespace alg {

TestPanel::TestPanel(QWidget* parent) : QWidget(parent) {
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(6, 4, 6, 4);

  // 按钮行：运行 + 摘要 + 用例管理
  auto* buttonRow = new QHBoxLayout;
  runButton_ = new QPushButton(tr("运行全部用例"), this);
  buttonRow->addWidget(runButton_);
  summaryLabel_ = new QLabel(tr("尚未运行"), this);
  summaryLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::text1().name()));
  summaryLabel_->setToolTip(tr("选择左侧题目后点击“运行全部用例”执行用例比对"));
  buttonRow->addWidget(summaryLabel_);
  buttonRow->addStretch(1);
  addButton_ = new QPushButton(tr("添加用例"), this);
  editButton_ = new QPushButton(tr("编辑"), this);
  toggleButton_ = new QPushButton(tr("启用/停用"), this);
  deleteButton_ = new QPushButton(tr("删除"), this);
  buttonRow->addWidget(addButton_);
  buttonRow->addWidget(editButton_);
  buttonRow->addWidget(toggleButton_);
  buttonRow->addWidget(deleteButton_);
  layout->addLayout(buttonRow);

  // 左：用例列表；右：结果列表（MVD，TDD 6.12.5）
  caseModel_ = new CaseListModel(this);
  caseList_ = new QListView(this);
  caseList_->setObjectName(QStringLiteral("caseList"));
  caseList_->setModel(caseModel_);
  caseList_->setToolTip(tr("本地测试用例（题目示例 + 自定义）"));

  resultModel_ = new TestResultListModel(this);
  resultList_ = new QListView(this);
  resultList_->setObjectName(QStringLiteral("testList"));
  resultList_->setModel(resultModel_);

  auto* splitter = new QSplitter(Qt::Horizontal, this);
  splitter->addWidget(caseList_);
  splitter->addWidget(resultList_);
  splitter->setStretchFactor(0, 1);
  splitter->setStretchFactor(1, 1);
  layout->addWidget(splitter, 1);

  connect(runButton_, &QPushButton::clicked, this, [this]() { emit testRequested(); });
  connect(addButton_, &QPushButton::clicked, this, [this]() { openEditDialog(nullptr); });
  connect(editButton_, &QPushButton::clicked, this, [this]() {
    const TestCase c = selectedCase();
    if (c.file.isEmpty()) return;
    openEditDialog(&c);
  });
  connect(deleteButton_, &QPushButton::clicked, this, [this]() {
    const TestCase c = selectedCase();
    if (c.file.isEmpty()) return;
    const auto ret = QMessageBox::question(
        this, tr("删除用例"),
        tr("确定删除 %1 吗？该操作不可恢复。").arg(c.file));
    if (ret == QMessageBox::Yes) emit caseDeleteRequested(c.file);
  });
  connect(toggleButton_, &QPushButton::clicked, this, [this]() {
    const TestCase c = selectedCase();
    if (c.file.isEmpty()) return;
    emit caseToggleRequested(c.file, !c.enabled);
  });

  // 选中联动：无选中时禁用编辑/停用/删除（交互细节，M4）
  const auto updateSelectionButtons = [this]() {
    const bool hasSelection = caseList_->currentIndex().isValid();
    editButton_->setEnabled(hasSelection);
    toggleButton_->setEnabled(hasSelection);
    deleteButton_->setEnabled(hasSelection);
    if (hasSelection) {
      const TestCase c = selectedCase();
      toggleButton_->setText(c.enabled ? tr("停用") : tr("启用"));
    }
  };
  connect(caseList_->selectionModel(), &QItemSelectionModel::currentChanged, this,
          [updateSelectionButtons](const QModelIndex&, const QModelIndex&) {
            updateSelectionButtons();
          });
  connect(caseList_, &QListView::doubleClicked, this, [this](const QModelIndex&) {
    const TestCase c = selectedCase();
    if (!c.file.isEmpty()) openEditDialog(&c);
  });
  updateSelectionButtons();
}

void TestPanel::openEditDialog(const TestCase* preset) {
  CaseEditDialog dialog(this);
  if (preset) dialog.setCase(*preset);
  if (dialog.exec() != QDialog::Accepted) return;
  TestCase c = dialog.resultCase();
  if (c.input.trimmed().isEmpty()) {
    QMessageBox::information(this, tr("编辑用例"), tr("输入不能为空"));
    return;
  }
  if (preset) c.file = preset->file;
  c.enabled = preset ? preset->enabled : true;
  c.source = preset ? preset->source : QStringLiteral("custom");
  emit caseSaveRequested(c);
}

TestCase TestPanel::selectedCase() const {
  const QModelIndex index = caseList_->currentIndex();
  if (!index.isValid()) return {};
  return caseModel_->caseAt(index.row());
}

void TestPanel::setResults(QVector<TestResult> results) {
  resultModel_->setResults(results);
  int passed = 0;
  int emptyExpected = 0;
  for (const auto& r : results) {
    if (r.passed) ++passed;
    if (r.expected.trimmed().isEmpty()) ++emptyExpected;
  }
  summaryLabel_->setText(tr("%1 / %2 通过").arg(passed).arg(results.size()));
  QString tip = tr("通过 %1 / 共 %2 个用例").arg(passed).arg(results.size());
  if (emptyExpected > 0)
    tip += tr("；%1 个用例期望输出为空，可在左侧用例列表「编辑」补全").arg(emptyExpected);
  summaryLabel_->setToolTip(tip);
}

void TestPanel::setCases(QVector<TestCase> cases) {
  caseModel_->setCases(std::move(cases));
  // 无选中时编辑/停用/删除禁用；选中态由 selectionModel 联动
  if (!caseList_->currentIndex().isValid()) {
    editButton_->setEnabled(false);
    toggleButton_->setEnabled(false);
    deleteButton_->setEnabled(false);
  }
}

void TestPanel::setCaseCount(int count) {
  if (count > 0) {
    summaryLabel_->setText(tr("共 %1 个启用用例").arg(count));
    summaryLabel_->setToolTip(tr("点击“运行全部用例”执行用例比对"));
  } else {
    summaryLabel_->setText(tr("暂无可用用例"));
  }
}

int TestPanel::passedCount() const {
  int passed = 0;
  for (int i = 0; i < resultModel_->rowCount(); ++i)
    if (resultModel_->data(resultModel_->index(i), TestResultListModel::PassedRole).toBool())
      ++passed;
  return passed;
}

}  // namespace alg
