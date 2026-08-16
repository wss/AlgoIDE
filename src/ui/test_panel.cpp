#include "ui/test_panel.h"

#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QListView>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSizePolicy>
#include <QSplitter>
#include <QVBoxLayout>

#include "ui/case_edit_dialog.h"
#include "ui/case_list_model.h"
#include "ui/theme_palette.h"

namespace alg {
namespace {

void styleReadonlyView(QPlainTextEdit* edit) {
  edit->setReadOnly(true);
  edit->setFont(QFont(QStringLiteral("Consolas"), 10));
  edit->setCursorWidth(0);
  edit->setMinimumHeight(0);
  edit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  edit->setTextInteractionFlags(Qt::TextSelectableByMouse);
}

}  // namespace

TestPanel::TestPanel(QWidget* parent) : QWidget(parent) {
  setMinimumHeight(0);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(6, 4, 6, 4);

  auto* buttonRow = new QHBoxLayout;
  runButton_ = new QPushButton(tr("运行全部用例"), this);
  buttonRow->addWidget(runButton_);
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

  summaryLabel_ = new QLabel(tr("尚未运行"), this);
  summaryLabel_->setToolTip(tr("选择左侧题目后点击“运行全部用例”执行用例比对"));
  layout->addWidget(summaryLabel_);

  caseModel_ = new CaseListModel(this);
  caseList_ = new QListView(this);
  caseList_->setObjectName(QStringLiteral("caseList"));
  caseList_->setModel(caseModel_);
  caseList_->setUniformItemSizes(true);
  caseList_->setToolTip(tr("本地测试用例（绿=通过，红=失败，黄=需注意，灰=未跑/停用）"));

  auto* detailPage = new QWidget(this);
  auto* detailLayout = new QVBoxLayout(detailPage);
  detailLayout->setContentsMargins(8, 4, 4, 4);
  detailLayout->setSpacing(4);

  detailStatus_ = new QLabel(tr("选中左侧用例查看详情"), detailPage);
  detailLayout->addWidget(detailStatus_);

  inputLabel_ = new QLabel(tr("输入"), detailPage);
  detailLayout->addWidget(inputLabel_);
  inputView_ = new QPlainTextEdit(detailPage);
  styleReadonlyView(inputView_);
  inputView_->setPlaceholderText(tr("用例输入"));
  inputView_->setMaximumBlockCount(500);
  detailLayout->addWidget(inputView_, 2);

  expectedLabel_ = new QLabel(tr("期望输出"), detailPage);
  detailLayout->addWidget(expectedLabel_);
  expectedView_ = new QPlainTextEdit(detailPage);
  styleReadonlyView(expectedView_);
  expectedView_->setPlaceholderText(tr("期望输出"));
  detailLayout->addWidget(expectedView_, 2);

  actualLabel_ = new QLabel(tr("实际输出"), detailPage);
  detailLayout->addWidget(actualLabel_);
  actualView_ = new QPlainTextEdit(detailPage);
  styleReadonlyView(actualView_);
  actualView_->setPlaceholderText(tr("运行后显示实际输出"));
  detailLayout->addWidget(actualView_, 2);

  auto* splitter = new QSplitter(Qt::Horizontal, this);
  splitter->addWidget(caseList_);
  splitter->addWidget(detailPage);
  splitter->setStretchFactor(0, 2);
  splitter->setStretchFactor(1, 3);
  splitter->setSizes({240, 420});
  layout->addWidget(splitter, 1);

  applySummaryStyle();
  applyDetailChrome();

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

  const auto updateSelectionButtons = [this]() {
    const bool hasSelection = caseList_->currentIndex().isValid();
    editButton_->setEnabled(hasSelection);
    toggleButton_->setEnabled(hasSelection);
    deleteButton_->setEnabled(hasSelection);
    if (hasSelection) {
      const TestCase c = selectedCase();
      toggleButton_->setText(c.enabled ? tr("停用") : tr("启用"));
    }
    updateDetail();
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
  int passed = 0;
  int emptyExpected = 0;
  bool anyTimedOut = false;
  bool anyCrashed = false;
  int caseRows = 0;
  for (const auto& r : results) {
    if (r.caseIndex < 0) continue;
    ++caseRows;
    if (r.passed) ++passed;
    if (r.expected.trimmed().isEmpty()) ++emptyExpected;
    if (r.timedOut) anyTimedOut = true;
    if (r.crashed) anyCrashed = true;
  }
  caseModel_->setResults(results);
  hasResults_ = true;
  lastHadTimeout_ = anyTimedOut;
  lastHadCrash_ = anyCrashed;

  QString summary = tr("通过 %1 / %2").arg(passed).arg(caseRows);
  if (!results.isEmpty()) {
    summary += tr(" · 总耗时 %1 ms").arg(results.first().durationMs, 0, 'f', 1);
    summary += tr(" · 退出码 %1").arg(results.first().exitCode);
  }
  if (anyCrashed)
    summary += tr(" · 程序异常退出 (code %1)").arg(results.first().exitCode);
  else if (anyTimedOut)
    summary += tr(" · 程序超时未结束");
  summaryLabel_->setText(summary);

  QString tip = tr("通过 %1 / 共 %2 个用例").arg(passed).arg(caseRows);
  if (emptyExpected > 0)
    tip += tr("；%1 个用例期望输出为空，可点「编辑」补全").arg(emptyExpected);
  summaryLabel_->setToolTip(tip);
  applySummaryStyle();

  // 自动选中首个失败/警告用例，便于立刻看对比
  for (int i = 0; i < caseModel_->rowCount(); ++i) {
    const int st = caseModel_->data(caseModel_->index(i), CaseListModel::RunStatusRole).toInt();
    if (st == static_cast<int>(CaseListModel::RunStatus::Failed) ||
        st == static_cast<int>(CaseListModel::RunStatus::Warning)) {
      caseList_->setCurrentIndex(caseModel_->index(i));
      break;
    }
  }
  updateDetail();
}

void TestPanel::setCases(QVector<TestCase> cases) {
  const QString prevFile = selectedCase().file;
  caseModel_->setCases(std::move(cases));
  if (!prevFile.isEmpty()) {
    for (int i = 0; i < caseModel_->rowCount(); ++i) {
      if (caseModel_->caseAt(i).file == prevFile) {
        caseList_->setCurrentIndex(caseModel_->index(i));
        break;
      }
    }
  }
  if (!caseList_->currentIndex().isValid()) {
    editButton_->setEnabled(false);
    toggleButton_->setEnabled(false);
    deleteButton_->setEnabled(false);
  }
  updateDetail();
}

void TestPanel::setCaseCount(int count) {
  hasResults_ = false;
  lastHadTimeout_ = false;
  lastHadCrash_ = false;
  caseModel_->clearResults();
  if (count > 0) {
    summaryLabel_->setText(tr("共 %1 个启用用例 · 尚未运行").arg(count));
    summaryLabel_->setToolTip(tr("点击“运行全部用例”或按 F7 执行比对"));
  } else {
    summaryLabel_->setText(tr("暂无可用用例"));
    summaryLabel_->setToolTip(tr("打开题目后会载入示例；也可点「添加用例」"));
  }
  applySummaryStyle();
  updateDetail();
}

void TestPanel::showProgress(const QString& text) {
  if (!summaryLabel_) return;
  summaryLabel_->setText(text);
  summaryLabel_->setToolTip(text);
  applySummaryStyle();
}

int TestPanel::passedCount() const {
  return caseModel_ ? caseModel_->passedCount() : 0;
}

void TestPanel::applySummaryStyle() {
  QColor color = theme::text1();
  if (hasResults_) {
    if (lastHadCrash_)
      color = theme::hard();
    else if (lastHadTimeout_)
      color = theme::medium();
  }
  summaryLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(color.name()));
}

void TestPanel::applyDetailChrome() {
  const QString muted = QStringLiteral("color: %1;").arg(theme::text1().name());
  if (inputLabel_) inputLabel_->setStyleSheet(muted);
  if (expectedLabel_) expectedLabel_->setStyleSheet(muted);
  if (actualLabel_) actualLabel_->setStyleSheet(muted);
}

void TestPanel::refreshTheme() {
  applySummaryStyle();
  applyDetailChrome();
  if (caseModel_) caseModel_->refreshVisuals();
  updateDetail();
}

void TestPanel::updateDetail() {
  if (!inputView_ || !expectedView_ || !actualView_ || !detailStatus_) return;
  const QModelIndex index = caseList_->currentIndex();
  if (!index.isValid()) {
    detailStatus_->setText(caseModel_->rowCount() == 0
                               ? tr("暂无用例。打开题目载入示例，或点「添加用例」。")
                               : tr("选中左侧用例查看输入 / 期望 / 实际输出"));
    detailStatus_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::text1().name()));
    inputView_->clear();
    expectedView_->clear();
    actualView_->clear();
    return;
  }

  const TestCase c = caseModel_->caseAt(index.row());
  inputView_->setPlainText(c.input);
  expectedView_->setPlainText(c.expectedOutput);

  const int st = caseModel_->data(index, CaseListModel::RunStatusRole).toInt();
  QString statusText;
  QColor statusColor = theme::text1();
  switch (static_cast<CaseListModel::RunStatus>(st)) {
    case CaseListModel::RunStatus::Passed:
      statusText = tr("状态：通过");
      statusColor = theme::easy();
      break;
    case CaseListModel::RunStatus::Failed:
      statusText = tr("状态：失败");
      statusColor = theme::hard();
      break;
    case CaseListModel::RunStatus::Warning:
      statusText = tr("状态：需注意（期望空 / 超时 / 异常）");
      statusColor = theme::medium();
      break;
    case CaseListModel::RunStatus::Disabled:
      statusText = tr("状态：已停用（不参与测试）");
      statusColor = theme::text2();
      break;
    case CaseListModel::RunStatus::NotRun:
    default:
      statusText = tr("状态：尚未运行");
      statusColor = theme::text2();
      break;
  }
  detailStatus_->setText(tr("%1 · %2").arg(c.file, statusText));
  detailStatus_->setStyleSheet(QStringLiteral("color: %1;").arg(statusColor.name()));

  if (caseModel_->hasResultForFile(c.file)) {
    const TestResult r = caseModel_->resultForFile(c.file);
    actualView_->setPlainText(r.actual);
    // 跑测期望以结果为准（与比对一致）；用例文件期望作对照
    if (!r.expected.isEmpty()) expectedView_->setPlainText(r.expected);
    if (r.crashed)
      actualView_->appendPlainText(tr("\n⚠ 程序异常退出 (code %1)").arg(r.exitCode));
    else if (r.timedOut)
      actualView_->appendPlainText(tr("\n⚠ 程序超时未结束"));
  } else {
    actualView_->clear();
  }
}

}  // namespace alg
