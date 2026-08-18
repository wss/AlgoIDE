#include "ui/settings_bridge.h"

#include <QColorDialog>
#include <QWidget>

#include "core/settings_service.h"
#include "ui/theme_palette.h"

namespace alg {

SettingsBridge::SettingsBridge(SettingsService* settings, QObject* parent)
    : QObject(parent), settings_(settings) {
  editorFgName_ = QStringLiteral("选择颜色…");
  loadFromSettings();
}

void SettingsBridge::setEditorFgFollow(bool v) {
  if (editorFgFollow_ == v) return;
  editorFgFollow_ = v;
  if (editorFgFollow_) {
    editorFgColor_ = QColor();
    editorFgName_ = QStringLiteral("选择颜色…");
  }
  emit changed();
}

void SettingsBridge::loadFromSettings() {
  if (!settings_) return;
  autosaveSec_ = settings_->autosaveIntervalSec();
  runTimeoutSec_ = settings_->runTimeoutMs() / 1000;
  compileTimeoutSec_ = settings_->compileTimeoutMs() / 1000;
  judgeFastSec_ = settings_->judgeFastPollMs() / 1000;
  judgeIntervalSec_ = settings_->judgePollIntervalMs() / 1000;
  judgeRetries_ = settings_->judgeMaxRetries();
  freshnessHours_ = settings_->listFreshnessHours();
  darkTheme_ = settings_->themeMode() != QLatin1String("light");
  ideFontPt_ = settings_->ideFontPointSize();
  editorFontPt_ = settings_->editorFontPointSize();
  const QString fg = settings_->editorFgColor();
  editorFgFollow_ = fg.isEmpty();
  editorFgColor_ = editorFgFollow_ ? QColor() : QColor(fg);
  editorFgName_ = editorFgFollow_ ? QStringLiteral("选择颜色…") : editorFgColor_.name();
  emit changed();
}

void SettingsBridge::saveToSettings() {
  if (!settings_) return;
  settings_->setAutosaveIntervalSec(autosaveSec_);
  settings_->setRunTimeoutMs(runTimeoutSec_ * 1000);
  settings_->setCompileTimeoutMs(compileTimeoutSec_ * 1000);
  settings_->setJudgePoll(judgeFastSec_ * 1000, judgeIntervalSec_ * 1000, judgeRetries_);
  settings_->setListFreshnessHours(freshnessHours_);
  settings_->setThemeMode(darkTheme_ ? QStringLiteral("dark") : QStringLiteral("light"));
  settings_->setIdeFontPointSize(ideFontPt_);
  settings_->setEditorFontPointSize(editorFontPt_);
  if (editorFgFollow_)
    settings_->setEditorFgColor(QString());
  else
    settings_->setEditorFgColor(editorFgColor_.isValid() ? editorFgColor_.name() : QString());
}

void SettingsBridge::pickEditorFg() {
  auto* parent = qobject_cast<QWidget*>(this->parent());
  const QColor picked = QColorDialog::getColor(
      editorFgColor_.isValid() ? editorFgColor_ : theme::text0(), parent,
      QStringLiteral("编辑器正文颜色"));
  if (!picked.isValid()) return;
  editorFgColor_ = picked;
  editorFgFollow_ = false;
  editorFgName_ = picked.name();
  emit changed();
}

void SettingsBridge::accept() {
  saveToSettings();
  emit accepted();
}

void SettingsBridge::reject() { emit rejected(); }

void SettingsBridge::openLogs() { emit openLogsRequested(); }

}  // namespace alg
