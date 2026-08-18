#include "ui/settings_dialog.h"

#include <QLabel>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWidget>
#include <QVBoxLayout>

#include "ui/qml_theme.h"
#include "ui/qml_theme_apply.h"
#include "ui/settings_bridge.h"

namespace alg {

SettingsDialog::SettingsDialog(SettingsService* settings, QWidget* parent)
    : QDialog(parent) {
  setWindowTitle(tr("设置"));
  setMinimumSize(480, 520);
  resize(520, 560);
  setModal(true);

  settingsBridge_ = new SettingsBridge(settings, this);
  qmlTheme_ = new QmlTheme(this);

  connect(settingsBridge_, &SettingsBridge::accepted, this, [this]() {
    emit settingsSaved();
    accept();
  });
  connect(settingsBridge_, &SettingsBridge::rejected, this, &QDialog::reject);
  connect(settingsBridge_, &SettingsBridge::openLogsRequested, this,
          &SettingsDialog::openLogsRequested);

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  setupQuickView();
  layout->addWidget(quickView_, 1);
}

void SettingsDialog::setupQuickView() {
  quickView_ = new QQuickWidget(this);
  quickView_->setObjectName(QStringLiteral("settingsQuick"));
  quickView_->setResizeMode(QQuickWidget::SizeRootObjectToView);
  quickView_->setClearColor(qmlTheme_->bg1());
  quickView_->setAttribute(Qt::WA_AlwaysStackOnTop, false);

  QQmlEngine::setObjectOwnership(settingsBridge_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(qmlTheme_, QQmlEngine::CppOwnership);

  QQmlContext* ctx = quickView_->rootContext();
  ctx->setContextProperty(QStringLiteral("settingsBridge"), settingsBridge_);
  ctx->setContextProperty(QStringLiteral("theme"), qmlTheme_);

  quickView_->setSource(QUrl(QStringLiteral("qrc:/qt/qml/AlgoIDE/qml/SettingsPane.qml")));
  if (quickView_->status() == QQuickWidget::Error) {
    const auto errs = quickView_->errors();
    QString msg = QStringLiteral("SettingsPane.qml load failed");
    for (const auto& e : errs) msg += QLatin1Char('\n') + e.toString();
    auto* fallback = new QLabel(msg, quickView_);
    fallback->setWordWrap(true);
    fallback->setStyleSheet(QStringLiteral("color:#f85149; padding:8px;"));
  }
  applyQmlThemeToQuickWidget(quickView_, qmlTheme_);
}

SettingsDialog::~SettingsDialog() {
  if (quickView_) {
    quickView_->setSource(QUrl());
    quickView_ = nullptr;
  }
}

}  // namespace alg
