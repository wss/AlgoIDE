#include "core/settings_service.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include "infra/log_service.h"
#include "infra/sqlite_store.h"

namespace alg {

namespace {
constexpr char kAutosaveSec[] = "autosave_interval_sec";
constexpr char kRunTimeoutMs[] = "run_timeout_ms";
constexpr char kCompileTimeoutMs[] = "compile_timeout_ms";
constexpr char kJudgeFastMs[] = "judge_fast_poll_ms";
constexpr char kJudgeIntervalMs[] = "judge_poll_interval_ms";
constexpr char kJudgeRetries[] = "judge_max_retries";
constexpr char kListFreshnessHours[] = "list_freshness_hours";
constexpr char kThemeMode[] = "theme_mode";
constexpr char kUiLayoutState[] = "ui.layout_state";
constexpr char kIdeFontPt[] = "ui.ide_font_point_size";
constexpr char kEditorFontPt[] = "editor.font_point_size";
constexpr char kEditorFg[] = "editor.fg_color";

int clampInt(int value, int lo, int hi, int fallback) {
  if (value < lo || value > hi) return fallback;
  return value;
}

int clampWrite(int value, int lo, int hi) {
  if (value < lo) return lo;
  if (value > hi) return hi;
  return value;
}

QString normalizeFgHex(const QString& hex) {
  QString trimmed = hex.trimmed();
  if (trimmed.startsWith(QLatin1Char('#'))) trimmed = trimmed.mid(1);
  if (trimmed.size() != 6) return QString();
  for (QChar ch : trimmed) {
    if (!ch.isDigit() && (ch.toLower() < QLatin1Char('a') || ch.toLower() > QLatin1Char('f')))
      return QString();
  }
  return QLatin1Char('#') + trimmed.toLower();
}
}  // namespace

SettingsService::SettingsService(SqliteStore* store, QObject* parent)
    : QObject(parent), store_(store) {}

QString SettingsService::get(const QString& key, const QString& fallback) const {
  if (!store_ || !store_->isOpen()) return fallback;
  QSqlQuery query(store_->database());
  query.prepare(QStringLiteral("SELECT value FROM settings WHERE key = ?"));
  query.addBindValue(key);
  if (!query.exec() || !query.next()) return fallback;
  const QString value = query.value(0).toString();
  return value.isEmpty() ? fallback : value;
}

void SettingsService::put(const QString& key, const QString& value) {
  if (!store_ || !store_->isOpen()) return;
  QSqlQuery query(store_->database());
  query.prepare(QStringLiteral(
      "INSERT INTO settings(key, value) VALUES(?, ?)"
      " ON CONFLICT(key) DO UPDATE SET value = excluded.value"));
  query.addBindValue(key);
  query.addBindValue(value.isEmpty() ? QVariant(QStringLiteral("")) : QVariant(value));
  if (!query.exec())
    LOG_WARN("settings write failed: {}",
             query.lastError().text().toStdString());
}

int SettingsService::autosaveIntervalSec() const {
  return get(QLatin1String(kAutosaveSec), QStringLiteral("60")).toInt();
}
void SettingsService::setAutosaveIntervalSec(int sec) {
  put(QLatin1String(kAutosaveSec), QString::number(sec));
}

int SettingsService::runTimeoutMs() const {
  return get(QLatin1String(kRunTimeoutMs), QStringLiteral("15000")).toInt();
}
void SettingsService::setRunTimeoutMs(int ms) {
  put(QLatin1String(kRunTimeoutMs), QString::number(ms));
}

int SettingsService::compileTimeoutMs() const {
  return get(QLatin1String(kCompileTimeoutMs), QStringLiteral("30000")).toInt();
}
void SettingsService::setCompileTimeoutMs(int ms) {
  put(QLatin1String(kCompileTimeoutMs), QString::number(ms));
}

int SettingsService::judgeFastPollMs() const {
  return get(QLatin1String(kJudgeFastMs), QStringLiteral("2000")).toInt();
}
int SettingsService::judgePollIntervalMs() const {
  return get(QLatin1String(kJudgeIntervalMs), QStringLiteral("60000")).toInt();
}
int SettingsService::judgeMaxRetries() const {
  return get(QLatin1String(kJudgeRetries), QStringLiteral("5")).toInt();
}
void SettingsService::setJudgePoll(int fastMs, int intervalMs, int retries) {
  put(QLatin1String(kJudgeFastMs), QString::number(fastMs));
  put(QLatin1String(kJudgeIntervalMs), QString::number(intervalMs));
  put(QLatin1String(kJudgeRetries), QString::number(retries));
}

int SettingsService::listFreshnessHours() const {
  return get(QLatin1String(kListFreshnessHours), QStringLiteral("24")).toInt();
}
void SettingsService::setListFreshnessHours(int hours) {
  put(QLatin1String(kListFreshnessHours), QString::number(hours));
}

QString SettingsService::themeMode() const {
  return get(QLatin1String(kThemeMode), QStringLiteral("dark"));
}
void SettingsService::setThemeMode(const QString& mode) {
  put(QLatin1String(kThemeMode), mode);
}

QString SettingsService::uiLayoutState() const {
  return get(QLatin1String(kUiLayoutState), QString());
}
void SettingsService::setUiLayoutState(const QString& state) {
  put(QLatin1String(kUiLayoutState), state);
}

int SettingsService::ideFontPointSize() const {
  return clampInt(get(QLatin1String(kIdeFontPt), QStringLiteral("10")).toInt(), 8, 16, 10);
}
void SettingsService::setIdeFontPointSize(int pointSize) {
  put(QLatin1String(kIdeFontPt), QString::number(clampWrite(pointSize, 8, 16)));
}

int SettingsService::editorFontPointSize() const {
  return clampInt(get(QLatin1String(kEditorFontPt), QStringLiteral("12")).toInt(), 10, 24, 12);
}
void SettingsService::setEditorFontPointSize(int pointSize) {
  put(QLatin1String(kEditorFontPt), QString::number(clampWrite(pointSize, 10, 24)));
}

QString SettingsService::editorFgColor() const {
  return normalizeFgHex(get(QLatin1String(kEditorFg), QString()));
}
void SettingsService::setEditorFgColor(const QString& hex) {
  put(QLatin1String(kEditorFg), normalizeFgHex(hex));
}

}  // namespace alg
