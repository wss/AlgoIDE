#include "ui/output_panel.h"

#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QListView>
#include <QPlainTextEdit>
#include <QTabWidget>
#include <QVBoxLayout>

#include "core/compiler_service.h"
#include "core/runner_engine.h"
#include "ui/error_list_model.h"
#include "ui/theme_palette.h"

namespace alg {

OutputPanel::OutputPanel(QWidget* parent) : QWidget(parent) {
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(6, 4, 6, 4);

  auto* inputLabel = new QLabel(tr("自定义输入（Run 时作为单用例）"), this);
  inputLabel->setStyleSheet(QStringLiteral("color: %1;").arg(theme::text1().name()));
  layout->addWidget(inputLabel);

  inputEdit_ = new QPlainTextEdit(this);
  inputEdit_->setMinimumHeight(56);   // 内容多时可撑高，最多 200（不再固定 56 截断）
  inputEdit_->setMaximumHeight(200);
  inputEdit_->setFont(QFont(QStringLiteral("Consolas"), 10));
  inputEdit_->setPlaceholderText(tr("nums = [2,7,11,15]\ntarget = 9"));
  layout->addWidget(inputEdit_);

  tabs_ = new QTabWidget(this);
  outputView_ = new QPlainTextEdit(this);
  outputView_->setReadOnly(true);
  outputView_->setFont(QFont(QStringLiteral("Consolas"), 10));
  tabs_->addTab(outputView_, tr("运行输出"));

  errorModel_ = new ErrorListModel(this);
  errorList_ = new QListView(this);
  errorList_->setObjectName(QStringLiteral("errorList"));
  errorList_->setModel(errorModel_);
  tabs_->addTab(errorList_, tr("编译错误"));
  layout->addWidget(tabs_, 1);

  connect(errorList_, &QListView::clicked, this, [this](const QModelIndex& index) {
    emit errorClicked(errorModel_->errorAt(index.row()));
  });
}

void OutputPanel::showRunResult(const RunResult& result) {
  QString text;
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

void OutputPanel::showBuildResult(const BuildResult& result) {
  if (result.success) {
    outputView_->setPlainText(tr("编译成功（%1 ms）").arg(result.durationMs, 0, 'f', 1));
  } else {
    QString text = tr("编译失败（退出码 %1）\n").arg(result.exitCode);
    if (!result.error.isEmpty()) text += tr("错误：%1\n").arg(result.error);
    text += QString::fromUtf8(result.stderrData);
    outputView_->setPlainText(text);
    errorModel_->setErrors(result.errors);
    tabs_->setCurrentIndex(result.errors.isEmpty() ? 0 : 1);
  }
}

QString OutputPanel::customInput() const {
  return inputEdit_->toPlainText().trimmed();
}

void OutputPanel::setCustomInput(const QString& text) {
  inputEdit_->setPlainText(text);
}

}  // namespace alg
