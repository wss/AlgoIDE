#include "ui/debug_panel.h"

#include <QLabel>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWidget>
#include <QVBoxLayout>

#include "ui/debug_models.h"
#include "ui/debug_panel_bridge.h"
#include "ui/qml_theme.h"
#include "ui/qml_theme_apply.h"

namespace alg {

DebugPanel::DebugPanel(QWidget* parent) : QWidget(parent) {
  setMinimumHeight(0);
  debugBridge_ = new DebugPanelBridge(this);
  stackModel_ = new DebugStackModel(this);
  localsModel_ = new DebugVarModel(this);
  watchModel_ = new DebugVarModel(this);
  qmlTheme_ = new QmlTheme(this);

  connect(debugBridge_, &DebugPanelBridge::startRequested, this, &DebugPanel::startRequested);
  connect(debugBridge_, &DebugPanelBridge::continueRequested, this, &DebugPanel::continueRequested);
  connect(debugBridge_, &DebugPanelBridge::pauseRequested, this, &DebugPanel::pauseRequested);
  connect(debugBridge_, &DebugPanelBridge::stopRequested, this, &DebugPanel::stopRequested);
  connect(debugBridge_, &DebugPanelBridge::stepOverRequested, this, &DebugPanel::stepOverRequested);
  connect(debugBridge_, &DebugPanelBridge::stepIntoRequested, this, &DebugPanel::stepIntoRequested);
  connect(debugBridge_, &DebugPanelBridge::stepOutRequested, this, &DebugPanel::stepOutRequested);
  connect(debugBridge_, &DebugPanelBridge::frameSelected, this, &DebugPanel::frameSelected);
  connect(debugBridge_, &DebugPanelBridge::watchAdded, this, &DebugPanel::watchAdded);
  connect(debugBridge_, &DebugPanelBridge::watchRemoved, this, &DebugPanel::watchRemoved);

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  refreshButtons(DebugState::Idle);
}

void DebugPanel::setupQuickView() {
  quickView_ = new QQuickWidget(this);
  quickView_->setObjectName(QStringLiteral("debugQuick"));
  quickView_->setResizeMode(QQuickWidget::SizeRootObjectToView);
  quickView_->setClearColor(qmlTheme_->bg1());
  quickView_->setAttribute(Qt::WA_AlwaysStackOnTop, false);

  QQmlEngine::setObjectOwnership(debugBridge_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(stackModel_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(localsModel_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(watchModel_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(qmlTheme_, QQmlEngine::CppOwnership);

  QQmlContext* ctx = quickView_->rootContext();
  ctx->setContextProperty(QStringLiteral("debugBridge"), debugBridge_);
  ctx->setContextProperty(QStringLiteral("stackModel"), stackModel_);
  ctx->setContextProperty(QStringLiteral("localsModel"), localsModel_);
  ctx->setContextProperty(QStringLiteral("watchModel"), watchModel_);
  ctx->setContextProperty(QStringLiteral("theme"), qmlTheme_);

  quickView_->setSource(QUrl(QStringLiteral("qrc:/qt/qml/AlgoIDE/qml/DebugPane.qml")));
  if (quickView_->status() == QQuickWidget::Error) {
    const auto errs = quickView_->errors();
    QString msg = QStringLiteral("DebugPane.qml load failed");
    for (const auto& e : errs) msg += QLatin1Char('\n') + e.toString();
    auto* fallback = new QLabel(msg, quickView_);
    fallback->setWordWrap(true);
    fallback->setStyleSheet(QStringLiteral("color:#f85149; padding:8px;"));
  }
  applyQmlThemeToQuickWidget(quickView_, qmlTheme_);
}

void DebugPanel::showEvent(QShowEvent* event) {
  QWidget::showEvent(event);
  if (quickView_) return;
  setupQuickView();
  static_cast<QVBoxLayout*>(layout())->addWidget(quickView_, 1);
}

DebugPanel::~DebugPanel() {
  if (quickView_) {
    quickView_->setSource(QUrl());
    quickView_ = nullptr;
  }
}

void DebugPanel::setState(DebugState state) {
  refreshButtons(state);
}

void DebugPanel::setStack(const QVector<DebugFrame>& frames) {
  stackModel_->setFrames(frames);
}

void DebugPanel::setLocals(const QVector<DebugVar>& vars) {
  localsModel_->setVars(vars);
}

void DebugPanel::setWatches(const QVector<DebugVar>& vars) {
  watchModel_->setVars(vars);
}

void DebugPanel::setStatusText(const QString& text) {
  debugBridge_->setStatusText(text);
}

void DebugPanel::refreshTheme() {
  applyQmlThemeToQuickWidget(quickView_, qmlTheme_);
}

void DebugPanel::refreshButtons(DebugState state) {
  // 与 MainWindow::updateActionEnablement 对齐：
  // Idle → 仅开始；Starting/Running → 仅停止（Running 可暂停）；Stopped → 继续+单步。
  const bool idle = state == DebugState::Idle;
  const bool running = state == DebugState::Running;
  const bool stopped = state == DebugState::Stopped;
  const bool sessionActive = !idle;
  debugBridge_->setButtons(/*start*/ idle, /*cont*/ stopped, /*pause*/ running,
                           /*stop*/ sessionActive, /*step*/ stopped);
  if (idle)
    debugBridge_->setStatusText(tr("在行号栏点击设置断点，然后开始调试。"));
  else if (state == DebugState::Starting)
    debugBridge_->setStatusText(tr("正在启动 gdb…"));
  else if (running)
    debugBridge_->setStatusText(tr("运行中"));
}

}  // namespace alg
