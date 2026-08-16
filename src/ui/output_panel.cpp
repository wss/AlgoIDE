#include "ui/output_panel.h"

#include <QEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QListView>
#include <QPlainTextEdit>
#include <QSizePolicy>
#include <QTabWidget>
#include <QTextCursor>
#include <QVBoxLayout>
#include <QWidget>

#include "core/compiler_service.h"
#include "core/runner_engine.h"
#include "ui/error_list_model.h"
#include "ui/theme_palette.h"

namespace alg {

namespace {

// 只读输出区：可鼠标选中复制，但不显示插入符（caret），悬停为箭头。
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
        auto* w = static_cast<QWidget*>(watched);
        if (w->cursor().shape() != Qt::ArrowCursor) w->setCursor(Qt::ArrowCursor);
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

  inputLabel_ = new QLabel(
      tr("自定义输入：运行时作为单用例运行；留空则批量运行全部测试用例"), this);
  layout->addWidget(inputLabel_);

  inputEdit_ = new QPlainTextEdit(this);
  inputEdit_->setMinimumHeight(0);  // 允许底栏被竖直分割条压矮
  inputEdit_->setMaximumHeight(200);
  inputEdit_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  inputEdit_->setFont(QFont(QStringLiteral("Consolas"), 10));
  inputEdit_->setPlaceholderText(tr("nums = [2,7,11,15]\ntarget = 9"));
  layout->addWidget(inputEdit_);

  tabs_ = new QTabWidget(this);
  tabs_->setMinimumHeight(0);

  // 「输出」页：运行结果（退出码 / stdout / stderr）
  outputView_ = new QPlainTextEdit(this);
  useArrowCursorOnReadOnly(outputView_);
  outputView_->setMinimumHeight(0);
  outputView_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  outputView_->setFont(QFont(QStringLiteral("Consolas"), 10));
  outputView_->setPlaceholderText(tr("运行结果（退出码 / stdout / stderr）显示在这里"));
  tabs_->addTab(outputView_, tr("输出"));

  // 「编译」页：原始编译器输出 + 可点击错误列表（现代 IDE 风格，M3）
  auto* buildPage = new QWidget(this);
  auto* buildLayout = new QVBoxLayout(buildPage);
  buildLayout->setContentsMargins(0, 0, 0, 0);
  buildLayout->setSpacing(2);
  buildView_ = new QPlainTextEdit(buildPage);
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
  errorList_->setMaximumHeight(120);  // 错误列表收纳在下方，保留点击定位
  errorList_->setMinimumHeight(0);
  buildLayout->addWidget(errorList_, 0);
  tabs_->addTab(buildPage, tr("编译"));

  layout->addWidget(tabs_, 1);

  connect(errorList_, &QListView::clicked, this, [this](const QModelIndex& index) {
    emit errorClicked(errorModel_->errorAt(index.row()));
  });
}

void OutputPanel::showCompiling() {
  tabs_->setCurrentIndex(1);  // 「编译」页（不抢外层/编辑器焦点）
  buildView_->setPlainText(tr("编译中…\n"));
}

void OutputPanel::showRunning(const QString& modeText) {
  tabs_->setCurrentIndex(0);
  outputView_->setPlainText(modeText.isEmpty() ? tr("运行中…\n")
                                               : tr("运行中…（%1）\n").arg(modeText));
}

void OutputPanel::showBuildResult(const BuildResult& result) {
  tabs_->setCurrentIndex(1);  // 成败均展示「编译」页
  if (result.success) {
    QString text = tr("编译成功（耗时 %1 ms）\n").arg(result.durationMs, 0, 'f', 1);
    // 警告等仍可能出现在 stderr；保留原始输出便于对照
    if (!result.stderrData.trimmed().isEmpty() || !result.stdoutData.trimmed().isEmpty()) {
      text += tr("--- 编译器输出 ---\n");
      if (!result.stdoutData.trimmed().isEmpty())
        text += QString::fromUtf8(result.stdoutData);
      if (!result.stderrData.trimmed().isEmpty())
        text += QString::fromUtf8(result.stderrData);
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

void OutputPanel::setCustomInput(const QString& text) {
  inputEdit_->setPlainText(text);
}

void OutputPanel::refreshTheme() {
  if (inputLabel_)
    inputLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::text1().name()));
}

}  // namespace alg
