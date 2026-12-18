#include "ui/log_panel.h"

#include <QDateTime>
#include <QFile>
#include <QLabel>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWidget>
#include <QSizePolicy>
#include <QTimer>
#include <QVBoxLayout>

#include "infra/log_service.h"
#include "ui/log_line_model.h"
#include "ui/log_panel_bridge.h"
#include "ui/qml_theme.h"
#include "ui/qml_theme_apply.h"

namespace alg {

LogPanel::LogPanel(QWidget* parent) : QWidget(parent) {
  setMinimumHeight(0);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

  logModel_ = new LogLineModel(this);
  logBridge_ = new LogPanelBridge(this);
  qmlTheme_ = new QmlTheme(this);

  connect(logBridge_, &LogPanelBridge::clearRequested, this, [this]() {
    logModel_->clear();
    jumpToFileEnd();
  });
  connect(logBridge_, &LogPanelBridge::followChanged, this, [this]() {
    if (logBridge_->follow()) readNewLines();
  });

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);

  pollTimer_ = new QTimer(this);
  pollTimer_->setInterval(500);
  connect(pollTimer_, &QTimer::timeout, this, &LogPanel::pollFile);
  pollTimer_->start();

  readNewLines();
}

void LogPanel::setupQuickView() {
  quickView_ = new QQuickWidget(this);
  quickView_->setObjectName(QStringLiteral("logQuick"));
  quickView_->setResizeMode(QQuickWidget::SizeRootObjectToView);
  quickView_->setClearColor(qmlTheme_->bg1());
  quickView_->setAttribute(Qt::WA_AlwaysStackOnTop, false);
  quickView_->setFocusPolicy(Qt::ClickFocus);

  QQmlEngine::setObjectOwnership(logModel_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(logBridge_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(qmlTheme_, QQmlEngine::CppOwnership);

  QQmlContext* ctx = quickView_->rootContext();
  ctx->setContextProperty(QStringLiteral("logModel"), logModel_);
  ctx->setContextProperty(QStringLiteral("logBridge"), logBridge_);
  ctx->setContextProperty(QStringLiteral("theme"), qmlTheme_);

  quickView_->setSource(QUrl(QStringLiteral("qrc:/qt/qml/AlgoIDE/qml/LogView.qml")));
  if (quickView_->status() == QQuickWidget::Error) {
    const auto errs = quickView_->errors();
    QString msg = QStringLiteral("LogView.qml load failed");
    for (const auto& e : errs) msg += QLatin1Char('\n') + e.toString();
    auto* fallback = new QLabel(msg, quickView_);
    fallback->setWordWrap(true);
    fallback->setStyleSheet(QStringLiteral("color:#f85149; padding:8px;"));
  }
  applyQmlThemeToQuickWidget(quickView_, qmlTheme_);
}

void LogPanel::appendSystemInfo(const QStringList& lines) {
  const QString ts = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
  QStringList formatted;
  formatted.reserve(lines.size());
  for (const QString& line : lines)
    formatted << QStringLiteral("[%1] [info] [sys] %2").arg(ts, line);
  logModel_->appendLines(formatted);
}

void LogPanel::pollFile() {
  readNewLines();
}

void LogPanel::readNewLines() {
  const QString path = LogService::logFilePath();
  if (path.isEmpty()) return;
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return;
  const qint64 size = file.size();
  if (size < offset_) {
    // 日志轮转/截断 → 从头重读
    offset_ = 0;
  }
  if (offset_ >= size) return;
  file.seek(offset_);
  const QByteArray data = file.read(size - offset_);
  offset_ = size;
  const QString text = QString::fromUtf8(data);
  const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
  logModel_->appendLines(lines);
}

void LogPanel::jumpToFileEnd() {
  QFile f(LogService::logFilePath());
  offset_ = f.exists() ? f.size() : 0;
}

void LogPanel::refreshTheme() {
  applyQmlThemeToQuickWidget(quickView_, qmlTheme_);
  if (logModel_) logModel_->refreshTheme();
}

void LogPanel::showEvent(QShowEvent* event) {
  QWidget::showEvent(event);
  if (quickView_) return;
  setupQuickView();
  static_cast<QVBoxLayout*>(layout())->addWidget(quickView_, 1);
}

LogPanel::~LogPanel() {
  if (quickView_) {
    quickView_->setSource(QUrl());
    quickView_ = nullptr;
  }
}

}  // namespace alg
