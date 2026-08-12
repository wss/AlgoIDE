#include "core/session_manager.h"

#include <QDateTime>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include "infra/log_service.h"
#include "infra/secure_storage.h"
#include "infra/sqlite_store.h"

namespace alg {

SessionManager::SessionManager(SecureStorage* storage, SqliteStore* store, QObject* parent)
    : QObject(parent), storage_(storage), store_(store) {}

bool SessionManager::restore() {
  const QByteArray encrypted = loadEncrypted();
  if (encrypted.isEmpty()) return false;
  if (!storage_ || !storage_->isAvailable()) return false;
  const QByteArray plain = storage_->decrypt(encrypted);
  if (plain.isEmpty()) {
    LOG_WARN("session restore: decrypt failed, clearing stored session");
    clearSession();
    return false;
  }
  active_ = plain;
  LOG_INFO("session restored for provider {}", providerId_.toStdString());
  return true;
}

bool SessionManager::setPendingCookie(const QByteArray& rawCookie, QString* error) {
  const QByteArray normalized = normalizeCookie(rawCookie, error);
  if (normalized.isEmpty()) return false;
  pending_ = normalized;
  return true;
}

bool SessionManager::commitPending(const QString& username, QString* error) {
  if (pending_.isEmpty()) {
    if (error) *error = QStringLiteral("没有待导入的 Cookie");
    return false;
  }
  if (!storage_ || !storage_->isAvailable()) {
    if (error) *error = QStringLiteral("安全存储不可用");
    return false;
  }
  const QByteArray encrypted = storage_->encrypt(pending_);
  if (encrypted.isEmpty()) {
    if (error) *error = QStringLiteral("Cookie 加密失败");
    return false;
  }
  if (!persistEncrypted(encrypted, error)) return false;
  active_ = pending_;
  pending_.clear();
  username_ = username;
  LOG_INFO("session imported (username={})", username.toStdString());
  return true;
}

void SessionManager::discardPending() {
  pending_.clear();
}

bool SessionManager::importSession(const QString& rawCookie, QString* error) {
  if (!setPendingCookie(rawCookie.toUtf8(), error)) return false;
  return commitPending({}, error);
}

void SessionManager::clearSession() {
  active_.clear();
  pending_.clear();
  username_.clear();
  if (store_ && store_->isOpen()) {
    QSqlQuery query(store_->database());
    query.prepare(QStringLiteral("DELETE FROM session WHERE provider_id = ?"));
    query.addBindValue(providerId_);
    if (!query.exec())
      LOG_WARN("session delete failed: {}", query.lastError().text().toStdString());
  }
  LOG_INFO("session cleared");
}

void SessionManager::markSessionExpired() {
  LOG_WARN("session expired");
  clearSession();
  emit sessionExpired();
}

QByteArray SessionManager::normalizeCookie(const QByteArray& raw, QString* error) {
  QByteArray normalized = raw.trimmed();
  if (normalized.isEmpty() || !normalized.contains('=')) {
    if (error) *error = QStringLiteral("Cookie 为空或格式不正确（应为 k=v; k2=v2）");
    return {};
  }
  return normalized;
}

bool SessionManager::persistEncrypted(const QByteArray& encrypted, QString* error) {
  if (!store_ || !store_->isOpen()) {
    if (error) *error = QStringLiteral("数据库不可用");
    return false;
  }
  QSqlQuery query(store_->database());
  query.prepare(
      QStringLiteral("INSERT INTO session(provider_id, encrypted_data, expires_at, created_at)"
                     " VALUES(?, ?, NULL, ?)"
                     " ON CONFLICT(provider_id) DO UPDATE SET"
                     " encrypted_data = excluded.encrypted_data,"
                     " created_at = excluded.created_at"));
  query.addBindValue(providerId_);
  query.addBindValue(encrypted);
  query.addBindValue(
      QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss.zzzZ")));
  if (!query.exec()) {
    if (error) *error = QStringLiteral("会话写入失败：%1").arg(query.lastError().text());
    LOG_ERROR("session upsert failed: {}", query.lastError().text().toStdString());
    return false;
  }
  return true;
}

QByteArray SessionManager::loadEncrypted() const {
  if (!store_ || !store_->isOpen()) return {};
  QSqlQuery query(store_->database());
  query.prepare(QStringLiteral("SELECT encrypted_data FROM session WHERE provider_id = ?"));
  query.addBindValue(providerId_);
  if (!query.exec() || !query.next()) return {};
  return query.value(0).toByteArray();
}

}  // namespace alg
