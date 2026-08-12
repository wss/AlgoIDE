#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

namespace alg {

class SecureStorage;
class SqliteStore;

// 会话管理（TDD 6.1 / 6.12.2）：Cookie 导入、DPAPI 加密落库、恢复、清除。
// 明文 Cookie 只存内存；落库前经 SecureStorage 加密（session 表）。
// 401/403 由上层触发 markSessionExpired() 以广播 sessionExpired。
class SessionManager : public QObject {
  Q_OBJECT

 public:
  SessionManager(SecureStorage* storage, SqliteStore* store, QObject* parent = nullptr);

  // 启动时从 session 表恢复；失败不视为致命。
  bool restore();

  // 待导入候选（内存，不落库），供 userStatus 校验后 commit。
  bool setPendingCookie(const QByteArray& rawCookie, QString* error);
  bool commitPending(const QString& username = {}, QString* error = nullptr);
  void discardPending();

  // 直接导入（调用方已完成校验）：等价 setPending + commit。
  bool importSession(const QString& rawCookie, QString* error);

  bool hasValidSession() const { return !active_.isEmpty(); }
  // 待校验候选优先，用于 NetworkClient 注入（Application 装配）。
  QByteArray sessionCookie() const { return pending_.isEmpty() ? active_ : pending_; }
  QByteArray pendingCookie() const { return pending_; }
  QString username() const { return username_; }

  void clearSession();
  void markSessionExpired();

 signals:
  void sessionExpired();

 private:
  static QByteArray normalizeCookie(const QByteArray& raw, QString* error);
  bool persistEncrypted(const QByteArray& encrypted, QString* error);
  QByteArray loadEncrypted() const;

  SecureStorage* storage_ = nullptr;
  SqliteStore* store_ = nullptr;
  QByteArray active_;
  QByteArray pending_;
  QString username_;
  QString providerId_ = QStringLiteral("leetcode-cn");
};

}  // namespace alg
