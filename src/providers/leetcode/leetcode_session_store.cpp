#include "providers/leetcode/leetcode_session_store.h"

#include <QDateTime>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include "infra/log_service.h"
#include "infra/secure_storage.h"
#include "infra/sqlite_store.h"

namespace alg::lc {

LeetCodeSessionStore::LeetCodeSessionStore(SecureStorage* storage, SqliteStore* store)
    : storage_(storage), store_(store) {}

bool LeetCodeSessionStore::save(const QList<LeetCodeCookie>& cookies, const QString& username) {
  if (!isEnabled()) return false;
  const QByteArray plain = serializeCookies(cookies);
  if (plain.isEmpty()) return false;
  const QByteArray encrypted = storage_->encrypt(plain);
  if (encrypted.isEmpty()) {
    LOG_ERROR("session encrypt failed");
    return false;
  }

  // 审计 C#15：expires_at 取 Cookie 最大过期时间（会话 Cookie 无过期则留空），不再恒 NULL
  QDateTime maxExpiry;
  for (const LeetCodeCookie& cookie : cookies) {
    if (cookie.expires.isValid() && (!maxExpiry.isValid() || cookie.expires > maxExpiry))
      maxExpiry = cookie.expires;
  }
  const QString expiresIso =
      maxExpiry.isValid() ? maxExpiry.toUTC().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss.zzzZ"))
                          : QString();

  QSqlQuery query(store_->database());
  query.prepare(
      QStringLiteral("INSERT INTO session(provider_id, encrypted_data, expires_at, username,"
                     " created_at) VALUES(?, ?, ?, ?, ?)"
                     " ON CONFLICT(provider_id) DO UPDATE SET"
                     " encrypted_data = excluded.encrypted_data,"
                     " expires_at = excluded.expires_at,"
                     " username = excluded.username,"
                     " created_at = excluded.created_at"));
  query.addBindValue(providerId_);
  query.addBindValue(encrypted);
  query.addBindValue(expiresIso);
  query.addBindValue(username);
  query.addBindValue(
      QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss.zzzZ")));
  if (!query.exec()) {
    LOG_ERROR("session upsert failed: {}", query.lastError().text().toStdString());
    return false;
  }
  LOG_INFO("[LeetCode] session persisted ({} cookies, encrypted, expires={})", cookies.size(),
           expiresIso.toStdString());
  return true;
}

QList<LeetCodeCookie> LeetCodeSessionStore::load() {
  if (!isEnabled()) return {};
  QSqlQuery query(store_->database());
  query.prepare(QStringLiteral("SELECT encrypted_data FROM session WHERE provider_id = ?"));
  query.addBindValue(providerId_);
  if (!query.exec() || !query.next()) return {};

  const QByteArray encrypted = query.value(0).toByteArray();
  if (encrypted.isEmpty()) return {};

  const QByteArray plain = storage_->decrypt(encrypted);
  if (plain.isEmpty()) {
    // 解密失败（密钥变更 / 数据损坏）：清除无效会话，避免下次再次报错
    LOG_WARN("session decrypt failed, clearing stored session");
    clear();
    return {};
  }

  QList<LeetCodeCookie> cookies = deserializeCookies(plain);
  if (cookies.isEmpty()) {
    // 旧格式（明文 Cookie 串）或损坏 JSON：视为无效会话并清除
    LOG_WARN("stored session is not in supported format, clearing");
    clear();
  }
  return cookies;
}

QString LeetCodeSessionStore::username() const {
  if (!store_ || !store_->isOpen()) return QString();
  QSqlQuery query(store_->database());
  query.prepare(QStringLiteral("SELECT username FROM session WHERE provider_id = ?"));
  query.addBindValue(providerId_);
  if (!query.exec() || !query.next()) return QString();
  return query.value(0).toString();
}

void LeetCodeSessionStore::clear() {
  if (!store_ || !store_->isOpen()) return;
  QSqlQuery query(store_->database());
  query.prepare(QStringLiteral("DELETE FROM session WHERE provider_id = ?"));
  query.addBindValue(providerId_);
  if (!query.exec()) LOG_WARN("session delete failed: {}", query.lastError().text().toStdString());
}

}  // namespace alg::lc
