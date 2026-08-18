#include "ui/status_bar.h"

#include <QLabel>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWidget>
#include <QSizePolicy>

#include "ui/qml_theme.h"
#include "ui/qml_theme_apply.h"
#include "ui/status_bar_model.h"
#include "ui/theme_palette.h"

namespace alg {

StatusBar::StatusBar(QWidget* parent) : QStatusBar(parent) {
  setSizeGripEnabled(true);
  statusModel_ = new StatusBarModel(this);
  qmlTheme_ = new QmlTheme(this);
  statusModel_->setEncodingText(QStringLiteral("UTF-8"));
  statusModel_->setStandardText(QStringLiteral("C++17"));
  statusModel_->setCursorText(tr("行 1, 列 1"));
  statusModel_->setSessionText(tr("未登录"));
  statusModel_->setToolchainText(tr("工具链：检测中…"));
  updateStatusIndicator();

  setupQuickView();
  addWidget(quickView_, 1);
  setFixedHeight(28);
}

void StatusBar::setupQuickView() {
  quickView_ = new QQuickWidget(this);
  quickView_->setObjectName(QStringLiteral("statusQuick"));
  quickView_->setResizeMode(QQuickWidget::SizeRootObjectToView);
  quickView_->setClearColor(qmlTheme_->bg0());
  quickView_->setAttribute(Qt::WA_AlwaysStackOnTop, false);
  quickView_->setMinimumHeight(24);
  quickView_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

  QQmlEngine::setObjectOwnership(statusModel_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(qmlTheme_, QQmlEngine::CppOwnership);

  QQmlContext* ctx = quickView_->rootContext();
  ctx->setContextProperty(QStringLiteral("statusModel"), statusModel_);
  ctx->setContextProperty(QStringLiteral("theme"), qmlTheme_);

  quickView_->setSource(QUrl(QStringLiteral("qrc:/qt/qml/AlgoIDE/qml/StatusBarPane.qml")));
  if (quickView_->status() == QQuickWidget::Error) {
    const auto errs = quickView_->errors();
    QString msg = QStringLiteral("StatusBarPane.qml load failed");
    for (const auto& e : errs) msg += QLatin1Char('\n') + e.toString();
    auto* fallback = new QLabel(msg, quickView_);
    fallback->setWordWrap(true);
  }
  applyQmlThemeToQuickWidget(quickView_, qmlTheme_);
  if (quickView_ && qmlTheme_) quickView_->setClearColor(qmlTheme_->bg0());
}

StatusBar::~StatusBar() {
  if (quickView_) {
    quickView_->setSource(QUrl());
    quickView_ = nullptr;
  }
}

void StatusBar::updateStatusIndicator() {
  if (busy_)
    statusModel_->setReady(tr("● 忙碌…"), theme::medium().name());
  else
    statusModel_->setReady(tr("● 就绪"), theme::easy().name());
}

void StatusBar::refreshTheme() {
  applyQmlThemeToQuickWidget(quickView_, qmlTheme_);
  if (quickView_ && qmlTheme_) quickView_->setClearColor(qmlTheme_->bg0());
  updateStatusIndicator();
}

void StatusBar::setBusy(bool busy) {
  busy_ = busy;
  updateStatusIndicator();
}

void StatusBar::setCursorPosition(int line, int column) {
  if (line <= 0) {
    statusModel_->setCursorText(tr("行 1, 列 1"));
    return;
  }
  statusModel_->setCursorText(tr("行 %1, 列 %2").arg(line).arg(column));
}

void StatusBar::setLanguageStandard(const QString& standard) {
  statusModel_->setStandardText(standard);
}

void StatusBar::setSessionStatus(const QString& username) {
  statusModel_->setSessionText(username.isEmpty() ? tr("未登录") : tr("已登录：%1").arg(username));
}

void StatusBar::setToolchainStatus(const QString& text) {
  statusModel_->setToolchainText(text);
}

void StatusBar::setToolchainName(const QString& name) {
  statusModel_->setToolchainText(name.isEmpty() ? tr("工具链") : name);
}

void StatusBar::setNetworkStatus(const QString& text) {
  statusModel_->setNetwork(text, !text.isEmpty());
}

}  // namespace alg
