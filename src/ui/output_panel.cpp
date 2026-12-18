#include "ui/output_panel.h"

#include <QComboBox>
#include <QEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QListView>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QTabWidget>
#include <QTextCursor>
#include <QVBoxLayout>

#include "common/problem.h"
#include "core/compiler_service.h"
#include "core/runner_engine.h"
#include "ui/error_list_model.h"
#include "ui/smooth_widgets.h"
#include "ui/theme_palette.h"

namespace alg {
namespace {

void useArrowCursorOnReadOnly(QPlainTextEdit* edit) {
  edit->setReadOnly(true);
  edit->setCursorWidth(0);
  edit->setTextInteractionFlags(Qt::TextSelectableByMouse);
  edit->setCursor(Qt::ArrowCursor);
  QWidget* viewport = edit->viewport();
  viewport->setCursor(Qt::ArrowCursor);
  struct Filter : QObject {
    using QObject::QObject;
    bool eventFilter(QObject* watched, QEvent* event) override {
      if (event->type() == QEvent::Enter || event->type() == QEvent::CursorChange) {
        auto* widget = static_cast<QWidget*>(watched);
        if (widget->cursor().shape() != Qt::ArrowCursor) widget->setCursor(Qt::ArrowCursor);
      }
      return false;
    }
  };
  viewport->installEventFilter(new Filter(edit));
}

}  // namespace

OutputPanel::OutputPanel(QWidget* parent) : QWidget(parent) {
  setMinimumHeight(0);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(6, 4, 6, 4);

  auto* inputHeader = new QHBoxLayout;
  inputHeader->setContentsMargins(0, 0, 0, 0);
  inputHeader->setSpacing(8);
  inputLabel_ = new QLabel(tr("自定义输入 · 当前：批量运行全部用例"), this);
  inputLabel_->setObjectName(QStringLiteral("customInputLabel"));
  inputHeader->addWidget(inputLabel_, 1);
  exampleCombo_ = new QComboBox(this);
  exampleCombo_->setObjectName(QStringLiteral("exampleComboBox"));
  exampleCombo_->setSizeAdjustPolicy(QComboBox::AdjustToContents);
  exampleCombo_->setToolTip(tr("切换示例只更新填入提示，不覆盖输入框内容"));
  inputHeader->addWidget(exampleCombo_);
  exampleHint_ = new QLabel(tr("空输入按 Tab 填入"), this);
  exampleHint_->setObjectName(QStringLiteral("exampleHint"));
  inputHeader->addWidget(exampleHint_);
  exampleButton_ = new SmoothButton(tr("使用示例"), this);
  exampleButton_->setObjectName(QStringLiteral("useExampleButton"));
  exampleButton_->setFlat(true);
  inputHeader->addWidget(exampleButton_);
  clearButton_ = new SmoothButton(tr("清空"), this);
  clearButton_->setObjectName(QStringLiteral("clearInputButton"));
  clearButton_->setFlat(true);
  clearButton_->setToolTip(tr("清空当前输入，清空后可选择示例填入"));
  inputHeader->addWidget(clearButton_);
  layout->addLayout(inputHeader);

  inputEdit_ = new QPlainTextEdit(this);
  inputEdit_->setObjectName(QStringLiteral("customInputEdit"));
  inputEdit_->setMinimumHeight(0);
  inputEdit_->setMaximumHeight(200);
  inputEdit_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  inputEdit_->setFont(QFont(QStringLiteral("Consolas"), 10));
  inputEdit_->setTabChangesFocus(false);
  inputEdit_->installEventFilter(this);
  layout->addWidget(inputEdit_);

  connect(exampleButton_, &QPushButton::clicked, this, &OutputPanel::acceptExampleInput);
  connect(clearButton_, &QPushButton::clicked, this, [this]() {
    inputEdit_->clear();
    inputEdit_->setFocus(Qt::OtherFocusReason);
  });
  connect(exampleCombo_, &QComboBox::currentIndexChanged, this, [this](int index) {
    if (index < 0 || index >= exampleInputs_.size()) return;
    exampleIndex_ = index;
    updateExampleUi();
  });
  connect(inputEdit_, &QPlainTextEdit::textChanged, this, &OutputPanel::updateExampleUi);
  connect(inputEdit_, &QPlainTextEdit::textChanged, this, &OutputPanel::customInputEdited);

  tabs_ = new QTabWidget(this);
  tabs_->setObjectName(QStringLiteral("outputTabs"));
  tabs_->setMinimumHeight(0);
  outputView_ = new QPlainTextEdit(this);
  outputView_->setObjectName(QStringLiteral("runOutputEdit"));
  useArrowCursorOnReadOnly(outputView_);
  outputView_->setMinimumHeight(0);
  outputView_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  outputView_->setFont(QFont(QStringLiteral("Consolas"), 10));
  outputView_->setPlaceholderText(tr("运行结果（退出码 / stdout / stderr）显示在这里"));
  tabs_->addTab(outputView_, tr("输出"));

  auto* buildPage = new QWidget(this);
  auto* buildLayout = new QVBoxLayout(buildPage);
  buildLayout->setContentsMargins(0, 0, 0, 0);
  buildLayout->setSpacing(2);
  buildView_ = new QPlainTextEdit(buildPage);
  buildView_->setObjectName(QStringLiteral("buildOutputEdit"));
  useArrowCursorOnReadOnly(buildView_);
  buildView_->setMinimumHeight(0);
  buildView_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  buildView_->setFont(QFont(QStringLiteral("Consolas"), 10));
  buildView_->setPlaceholderText(tr("编译输出（g++ stdout / stderr）显示在这里"));
  buildLayout->addWidget(buildView_, 1);
  errorModel_ = new ErrorListModel(buildPage);
  errorList_ = new QListView(buildPage);
  errorList_->setObjectName(QStringLiteral("errorList"));
  errorList_->setModel(errorModel_);
  errorList_->setMaximumHeight(120);
  errorList_->setMinimumHeight(0);
  errorList_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  errorList_->setFont(QFont(QStringLiteral("Consolas"), 9));
  errorList_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::hard().name()));
  errorList_->hide();
  buildLayout->addWidget(errorList_);
  tabs_->addTab(buildPage, tr("编译"));
  layout->addWidget(tabs_, 1);

  connect(errorList_, &QListView::clicked, this, [this](const QModelIndex& index) {
    emit errorClicked(errorModel_->errorAt(index.row()));
  });
  connect(errorModel_, &QAbstractItemModel::modelReset, this,
          [this]() { errorList_->setVisible(errorModel_->rowCount() > 0); });
  updateExampleUi();
}

void OutputPanel::showCompiling() {
  tabs_->setCurrentIndex(1);
  buildView_->setPlainText(tr("编译中…\n"));
}

void OutputPanel::showRunning(const QString& modeText) {
  tabs_->setCurrentIndex(0);
  outputView_->setPlainText(modeText.isEmpty() ? tr("运行中…\n")
                                               : tr("运行中…（%1）\n").arg(modeText));
}

void OutputPanel::showBuildResult(const BuildResult& result) {
  tabs_->setCurrentIndex(1);
  if (result.success) {
    QString text = tr("编译成功（耗时 %1 ms）\n").arg(result.durationMs, 0, 'f', 1);
    if (!result.stderrData.trimmed().isEmpty() || !result.stdoutData.trimmed().isEmpty()) {
      text += tr("--- 编译器输出 ---\n");
      if (!result.stdoutData.trimmed().isEmpty()) text += QString::fromUtf8(result.stdoutData);
      if (!result.stderrData.trimmed().isEmpty()) text += QString::fromUtf8(result.stderrData);
    }
    buildView_->setPlainText(text);
    errorModel_->setErrors({});
    return;
  }
  QString text = tr("编译失败（退出码 %1，耗时 %2 ms）\n")
                     .arg(result.exitCode)
                     .arg(result.durationMs, 0, 'f', 1);
  if (!result.error.isEmpty()) text += tr("错误：%1\n").arg(result.error);
  text += tr("--- 编译器输出 ---\n%1").arg(QString::fromUtf8(result.stderrData));
  buildView_->setPlainText(text);
  errorModel_->setErrors(result.errors);
}

void OutputPanel::showRunResult(const RunResult& result, const QString& modeText) {
  QString text;
  if (!modeText.isEmpty()) text += tr("运行模式：%1\n").arg(modeText);
  text += tr("退出码：%1    耗时：%2 ms%3\n")
              .arg(result.exitCode)
              .arg(result.durationMs, 0, 'f', 1)
              .arg(result.timedOut ? tr("    ⚠ 已超时终止") : QString());
  if (!result.error.isEmpty()) text += tr("错误：%1\n").arg(result.error);
  text += QStringLiteral("--- stdout ---\n%1\n--- stderr ---\n%2")
              .arg(QString::fromUtf8(result.stdoutData), QString::fromUtf8(result.stderrData));
  outputView_->setPlainText(text);
  tabs_->setCurrentIndex(0);
}

void OutputPanel::beginDebugOutput() {
  tabs_->setCurrentIndex(0);
  outputView_->setPlainText(tr("调试已启动（命中断点后可在「调试」页查看变量）\n--- stdout ---\n"));
}

void OutputPanel::appendOutput(const QString& text) {
  if (text.isEmpty()) return;
  outputView_->moveCursor(QTextCursor::End);
  outputView_->insertPlainText(text);
  outputView_->moveCursor(QTextCursor::End);
}

QString OutputPanel::customInput() const {
  return inputEdit_->toPlainText().trimmed();
}

QString OutputPanel::customInputDraft() const {
  return inputEdit_->toPlainText();
}

void OutputPanel::setCustomInput(const QString& text) {
  inputEdit_->setPlainText(text);
}

void OutputPanel::setProblemExample(const ProblemDetail& detail) {
  examplesLoading_ = false;
  exampleInputs_.clear();
  if (!detail.examples.isEmpty()) {
    for (const ProblemExample& example : detail.examples) exampleInputs_ << example.input;
  } else if (!detail.sampleTestCase.trimmed().isEmpty()) {
    exampleInputs_ << detail.sampleTestCase;
  }
  exampleIndex_ = 0;
  {
    const QSignalBlocker blocker(exampleCombo_);
    exampleCombo_->clear();
    for (int i = 0; i < exampleInputs_.size(); ++i)
      exampleCombo_->addItem(tr("示例 %1").arg(i + 1));
    exampleCombo_->setCurrentIndex(exampleInputs_.isEmpty() ? -1 : 0);
  }
  updateExampleUi();
}

void OutputPanel::setExampleInput(const QString& text) {
  examplesLoading_ = false;
  exampleInputs_.clear();
  if (!text.trimmed().isEmpty()) exampleInputs_ << text;
  exampleIndex_ = 0;
  {
    const QSignalBlocker blocker(exampleCombo_);
    exampleCombo_->clear();
    if (!exampleInputs_.isEmpty()) {
      exampleCombo_->addItem(tr("示例 1"));
      exampleCombo_->setCurrentIndex(0);
    }
  }
  updateExampleUi();
}

void OutputPanel::beginProblemLoading() {
  examplesLoading_ = true;
  exampleInputs_.clear();
  exampleIndex_ = 0;
  {
    const QSignalBlocker blocker(exampleCombo_);
    exampleCombo_->clear();
  }
  updateExampleUi();
}

void OutputPanel::finishProblemLoading() {
  if (!examplesLoading_) return;
  examplesLoading_ = false;
  updateExampleUi();
}

void OutputPanel::fillExampleInput(int index) {
  if (examplesLoading_ || !inputEdit_->toPlainText().isEmpty() || index < 0 ||
      index >= exampleInputs_.size() || exampleInputs_.at(index).trimmed().isEmpty())
    return;
  exampleIndex_ = index;
  exampleCombo_->setCurrentIndex(index);
  acceptExampleInput();
}

QString OutputPanel::currentExampleInput() const {
  return exampleIndex_ >= 0 && exampleIndex_ < exampleInputs_.size()
             ? exampleInputs_.at(exampleIndex_)
             : QString();
}

void OutputPanel::updateExampleUi() {
  const QString exampleText = currentExampleInput();
  const bool hasExample = !examplesLoading_ && !exampleText.trimmed().isEmpty();
  const bool inputEmpty = inputEdit_->toPlainText().isEmpty();
  inputEdit_->setPlaceholderText(
      examplesLoading_
          ? tr("当前题示例加载中…")
          : (hasExample ? exampleText : tr("暂无当前题示例，可手动输入；留空运行全部用例")));
  inputLabel_->setText(inputEdit_->toPlainText().trimmed().isEmpty()
                           ? tr("自定义输入 · 当前：批量运行全部用例")
                           : tr("自定义输入 · 当前：单用例运行"));
  exampleCombo_->setVisible(!examplesLoading_ && exampleInputs_.size() > 1);
  exampleCombo_->setEnabled(!examplesLoading_);
  exampleHint_->setVisible(hasExample);
  exampleButton_->setEnabled(hasExample && inputEmpty);
  exampleButton_->setToolTip(
      examplesLoading_
          ? tr("当前题示例加载中")
          : (!hasExample ? tr("当前题目暂无可用示例")
                         : (inputEmpty ? tr("填入当前选中的示例（也可按 Tab）")
                                       : tr("清空当前输入后才能填入示例，已有内容不会被覆盖"))));
  clearButton_->setEnabled(!inputEmpty);
}

void OutputPanel::acceptExampleInput() {
  const QString exampleText = currentExampleInput();
  if (examplesLoading_ || exampleText.trimmed().isEmpty() || !inputEdit_->toPlainText().isEmpty())
    return;
  inputEdit_->setPlainText(exampleText);
  inputEdit_->moveCursor(QTextCursor::End);
  inputEdit_->setFocus(Qt::OtherFocusReason);
}

bool OutputPanel::eventFilter(QObject* watched, QEvent* event) {
  if (watched == inputEdit_ && event->type() == QEvent::KeyPress) {
    const auto* keyEvent = static_cast<QKeyEvent*>(event);
    if (keyEvent->key() == Qt::Key_Tab && keyEvent->modifiers() == Qt::NoModifier) {
      if (!currentExampleInput().trimmed().isEmpty() && inputEdit_->toPlainText().isEmpty()) {
        acceptExampleInput();
        return true;
      }
    }
  }
  return QWidget::eventFilter(watched, event);
}

void OutputPanel::refreshTheme() {
  if (inputLabel_)
    inputLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::text1().name()));
  if (exampleHint_)
    exampleHint_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::text2().name()));
  if (errorList_) errorList_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::hard().name()));
}

}  // namespace alg
