#include "ui/test_panel.h"

#include <QLabel>
#include <QMessageBox>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWidget>
#include <QSizePolicy>
#include <QVBoxLayout>

#include "ui/case_edit_dialog.h"
#include "ui/case_list_model.h"
#include "ui/qml_theme.h"
#include "ui/qml_theme_apply.h"
#include "ui/test_panel_bridge.h"
#include "ui/theme_palette.h"

namespace alg {

TestPanel::TestPanel(QWidget* parent) : QWidget(parent) {
  setMinimumHeight(0);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);

  caseModel_ = new CaseListModel(this);
  testBridge_ = new TestPanelBridge(this);
  qmlTheme_ = new QmlTheme(this);
  applySummary(tr("尚未运行"), tr("选择左侧题目后点击“运行全部用例”执行用例比对"));

  connect(testBridge_, &TestPanelBridge::selectedRowChanged, this, [this]() {
    updateSelectionChrome();
    updateDetail();
  });
  connect(testBridge_, &TestPanelBridge::editRequested, this, [this]() {
    const TestCase c = selectedCase();
    if (!c.file.isEmpty()) openEditDialog(&c);
  });
  connect(testBridge_, &TestPanelBridge::runRequested, this, &TestPanel::testRequested);
  connect(testBridge_, &TestPanelBridge::addRequested, this, [this]() { openEditDialog(nullptr); });
  connect(testBridge_, &TestPanelBridge::deleteRequested, this, [this]() {
    const TestCase c = selectedCase();
    if (c.file.isEmpty()) return;
    const auto ret = QMessageBox::question(this, tr("删除用例"),
                                           tr("确定删除 %1 吗？该操作不可恢复。").arg(c.file));
    if (ret == QMessageBox::Yes) emit caseDeleteRequested(c.file);
  });
  connect(testBridge_, &TestPanelBridge::toggleRequested, this, [this]() {
    const TestCase c = selectedCase();
    if (c.file.isEmpty()) return;
    emit caseToggleRequested(c.file, !c.enabled);
  });

  updateSelectionChrome();
}

void TestPanel::setupQuickView() {
  quickView_ = new QQuickWidget(this);
  quickView_->setObjectName(QStringLiteral("testQuick"));
  quickView_->setResizeMode(QQuickWidget::SizeRootObjectToView);
  quickView_->setClearColor(qmlTheme_->bg1());
  quickView_->setAttribute(Qt::WA_AlwaysStackOnTop, false);
  quickView_->setFocusPolicy(Qt::ClickFocus);

  QQmlEngine::setObjectOwnership(caseModel_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(testBridge_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(qmlTheme_, QQmlEngine::CppOwnership);

  QQmlContext* ctx = quickView_->rootContext();
  ctx->setContextProperty(QStringLiteral("caseModel"), caseModel_);
  ctx->setContextProperty(QStringLiteral("testBridge"), testBridge_);
  ctx->setContextProperty(QStringLiteral("theme"), qmlTheme_);

  quickView_->setSource(QUrl(QStringLiteral("qrc:/qt/qml/AlgoIDE/qml/TestPane.qml")));
  if (quickView_->status() == QQuickWidget::Error) {
    const auto errs = quickView_->errors();
    QString msg = QStringLiteral("TestPane.qml load failed");
    for (const auto& e : errs) msg += QLatin1Char('\n') + e.toString();
    auto* fallback = new QLabel(msg, quickView_);
    fallback->setWordWrap(true);
    fallback->setStyleSheet(QStringLiteral("color:#f85149; padding:8px;"));
  }
  applyQmlThemeToQuickWidget(quickView_, qmlTheme_);
}

void TestPanel::showEvent(QShowEvent* event) {
  QWidget::showEvent(event);
  // 非首屏标签页按需创建 QML 引擎和渲染资源（AC-08）。
  if (quickView_) return;
  setupQuickView();
  static_cast<QVBoxLayout*>(layout())->addWidget(quickView_, 1);
}

TestPanel::~TestPanel() {
  if (quickView_) {
    quickView_->setSource(QUrl());
    quickView_ = nullptr;
  }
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
  const int row = testBridge_ ? testBridge_->selectedRow() : -1;
  if (row < 0 || !caseModel_) return {};
  return caseModel_->caseAt(row);
}

void TestPanel::updateSelectionChrome() {
  const bool hasSelection = testBridge_ && testBridge_->selectedRow() >= 0 &&
                            testBridge_->selectedRow() < caseModel_->rowCount();
  if (hasSelection) {
    const TestCase c = selectedCase();
    testBridge_->setToggleLabel(c.enabled ? tr("停用") : tr("启用"));
  } else {
    testBridge_->setToggleLabel(tr("启用/停用"));
  }
}

void TestPanel::applySummary(const QString& text, const QString& tip) {
  QColor color = theme::text1();
  if (hasResults_) {
    if (lastHadCrash_)
      color = theme::hard();
    else if (lastHadTimeout_)
      color = theme::medium();
  }
  testBridge_->setSummary(text, color);
  Q_UNUSED(tip);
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

  QString tip = tr("通过 %1 / 共 %2 个用例").arg(passed).arg(caseRows);
  if (emptyExpected > 0) tip += tr("；%1 个用例期望输出为空，可点「编辑」补全").arg(emptyExpected);
  applySummary(summary, tip);

  int selectRow = -1;
  for (int i = 0; i < caseModel_->rowCount(); ++i) {
    const int st = caseModel_->data(caseModel_->index(i), CaseListModel::RunStatusRole).toInt();
    if (st == static_cast<int>(CaseListModel::RunStatus::Failed) ||
        st == static_cast<int>(CaseListModel::RunStatus::Warning)) {
      selectRow = i;
      break;
    }
  }
  if (selectRow >= 0) testBridge_->setSelectedRow(selectRow);
  updateSelectionChrome();
  updateDetail();
}

void TestPanel::setCases(QVector<TestCase> cases) {
  const QString prevFile = selectedCase().file;
  caseModel_->setCases(std::move(cases));
  int selectRow = -1;
  if (!prevFile.isEmpty()) {
    for (int i = 0; i < caseModel_->rowCount(); ++i) {
      if (caseModel_->caseAt(i).file == prevFile) {
        selectRow = i;
        break;
      }
    }
  }
  testBridge_->setSelectedRow(selectRow);
  updateSelectionChrome();
  updateDetail();
}

void TestPanel::setCaseCount(int count) {
  hasResults_ = false;
  lastHadTimeout_ = false;
  lastHadCrash_ = false;
  caseModel_->clearResults();
  if (count > 0) {
    applySummary(tr("共 %1 个启用用例 · 尚未运行").arg(count),
                 tr("点击“运行全部用例”或按 F7 执行比对"));
  } else {
    applySummary(tr("暂无可用用例"), tr("打开题目后会载入示例；也可点「添加用例」"));
  }
  updateDetail();
}

void TestPanel::showProgress(const QString& text) {
  applySummary(text, text);
}

int TestPanel::passedCount() const {
  return caseModel_ ? caseModel_->passedCount() : 0;
}

void TestPanel::refreshTheme() {
  applyQmlThemeToQuickWidget(quickView_, qmlTheme_);
  if (caseModel_) caseModel_->refreshVisuals();
  applySummary(testBridge_->summaryText());
  updateDetail();
}

void TestPanel::updateDetail() {
  if (!testBridge_ || !caseModel_) return;
  const int row = testBridge_->selectedRow();
  if (row < 0 || row >= caseModel_->rowCount()) {
    testBridge_->setDetail(caseModel_->rowCount() == 0
                               ? tr("暂无用例。打开题目载入示例，或点「添加用例」。")
                               : tr("选中左侧用例查看输入 / 期望 / 实际输出"),
                           theme::text1(), {}, {}, {});
    return;
  }

  const TestCase c = caseModel_->caseAt(row);
  QString expected = c.expectedOutput;
  QString actual;
  const int st = caseModel_->data(caseModel_->index(row), CaseListModel::RunStatusRole).toInt();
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

  if (caseModel_->hasResultForFile(c.file)) {
    const TestResult r = caseModel_->resultForFile(c.file);
    actual = r.actual;
    if (!r.expected.isEmpty()) expected = r.expected;
    if (r.crashed)
      actual += tr("\n⚠ 程序异常退出 (code %1)").arg(r.exitCode);
    else if (r.timedOut)
      actual += tr("\n⚠ 程序超时未结束");
  }

  testBridge_->setDetail(tr("%1 · %2").arg(c.file, statusText), statusColor, c.input, expected,
                         actual);
}

}  // namespace alg
