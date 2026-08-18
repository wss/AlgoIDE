#include "ui/output_panel.h"

#include <QFont>
#include <QLabel>
#include <QPlainTextEdit>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWidget>
#include <QSizePolicy>
#include <QVBoxLayout>

#include "core/compiler_service.h"
#include "core/runner_engine.h"
#include "ui/error_list_model.h"
#include "ui/output_panel_bridge.h"
#include "ui/output_text_model.h"
#include "ui/qml_theme.h"
#include "ui/qml_theme_apply.h"
#include "ui/theme_palette.h"

namespace alg {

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

  runModel_ = new OutputTextModel(
      tr("运行结果（退出码 / stdout / stderr）显示在这里"), this);
  buildModel_ = new OutputTextModel(
      tr("编译输出（g++ stdout / stderr）显示在这里"), this);
  errorModel_ = new ErrorListModel(this);
  outputBridge_ = new OutputPanelBridge(this);
  qmlTheme_ = new QmlTheme(this);

  connect(outputBridge_, &OutputPanelBridge::errorActivated, this, [this](int row) {
    emit errorClicked(errorModel_->errorAt(row));
  });

  setupQuickView();
  layout->addWidget(quickView_, 1);
}

void OutputPanel::setupQuickView() {
  quickView_ = new QQuickWidget(this);
  quickView_->setObjectName(QStringLiteral("outputQuick"));
  quickView_->setResizeMode(QQuickWidget::SizeRootObjectToView);
  quickView_->setClearColor(qmlTheme_->bg1());
  quickView_->setAttribute(Qt::WA_AlwaysStackOnTop, false);
  quickView_->setFocusPolicy(Qt::ClickFocus);

  QQmlEngine::setObjectOwnership(runModel_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(buildModel_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(errorModel_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(outputBridge_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(qmlTheme_, QQmlEngine::CppOwnership);

  QQmlContext* ctx = quickView_->rootContext();
  ctx->setContextProperty(QStringLiteral("runModel"), runModel_);
  ctx->setContextProperty(QStringLiteral("buildModel"), buildModel_);
  ctx->setContextProperty(QStringLiteral("errorModel"), errorModel_);
  ctx->setContextProperty(QStringLiteral("outputBridge"), outputBridge_);
  ctx->setContextProperty(QStringLiteral("theme"), qmlTheme_);

  quickView_->setSource(QUrl(QStringLiteral("qrc:/qt/qml/AlgoIDE/qml/OutputPane.qml")));
  if (quickView_->status() == QQuickWidget::Error) {
    const auto errs = quickView_->errors();
    QString msg = QStringLiteral("OutputPane.qml load failed");
    for (const auto& e : errs) msg += QLatin1Char('\n') + e.toString();
    auto* fallback = new QLabel(msg, quickView_);
    fallback->setWordWrap(true);
    fallback->setStyleSheet(QStringLiteral("color:#f85149; padding:8px;"));
  }
  applyQmlThemeToQuickWidget(quickView_, qmlTheme_);
}

void OutputPanel::showCompiling() {
  outputBridge_->setCurrentTab(1);
  buildModel_->setText(tr("编译中…\n"));
}

void OutputPanel::showRunning(const QString& modeText) {
  outputBridge_->setCurrentTab(0);
  runModel_->setText(modeText.isEmpty() ? tr("运行中…\n")
                                        : tr("运行中…（%1）\n").arg(modeText));
}

void OutputPanel::showBuildResult(const BuildResult& result) {
  outputBridge_->setCurrentTab(1);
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
    buildModel_->setText(text);
    errorModel_->setErrors({});
    return;
  }
  QString text = tr("编译失败（退出码 %1，耗时 %2 ms）\n")
                     .arg(result.exitCode)
                     .arg(result.durationMs, 0, 'f', 1);
  if (!result.error.isEmpty()) text += tr("错误：%1\n").arg(result.error);
  text += tr("--- 编译器输出 ---\n%1").arg(QString::fromUtf8(result.stderrData));
  buildModel_->setText(text);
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
  runModel_->setText(text);
  outputBridge_->setCurrentTab(0);
}

void OutputPanel::beginDebugOutput() {
  outputBridge_->setCurrentTab(0);
  runModel_->setText(
      tr("调试已启动（命中断点后可在「调试」页查看变量）\n--- stdout ---\n"));
}

void OutputPanel::appendOutput(const QString& text) {
  runModel_->appendText(text);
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
  applyQmlThemeToQuickWidget(quickView_, qmlTheme_);
}

OutputPanel::~OutputPanel() {
  if (quickView_) {
    quickView_->setSource(QUrl());
    quickView_ = nullptr;
  }
}

}  // namespace alg
