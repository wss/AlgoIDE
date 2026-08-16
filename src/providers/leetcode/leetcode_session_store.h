#pragma once

#include <QList>
#include <QString>

#include "providers/leetcode/leetcode_cookie.h"

namespace alg {

class SecureStorage;
class SqliteStore;

namespace lc {

// LeetCode 会话持久化（TDD 6.1 持久化 / Phase 8）。
// 链路：Cookie 列表 → JSON（serializeCookies）→ SecureStorage（DPAPI）加密 →
// SqliteStore session 表 upsert（provider_id="leetcode-cn"）。
// 明文 Cookie 只存在于内存，禁止明文落盘（config.json / ini / 明文数据库一律不允许）。
// storage 或 store 缺失时视为持久化未启用：save 返回 false，load 返回空。
class LeetCodeSessionStore {
 public:
  LeetCodeSessionStore(SecureStorage* storage, SqliteStore* store);

  bool isEnabled() const { return storage_ != nullptr && store_ != nullptr; }

  // 覆盖保存当前 provider 的会话；序列化/加密/写入任一失败返回 false。
  // username（明文非敏感）与 Cookie 最大过期时间一并落库（审计 C#9/C#15）。
  bool save(const QList<LeetCodeCookie>& cookies, const QString& username = QString());
  // 恢复：解密 + 解析。无记录 / 解密失败 / 非本格式 → 空列表（无效行会被清除，
  // 含旧版明文 Cookie 串格式——不迁移，重新登录一次）。
  QList<LeetCodeCookie> load();
  // 读取落库的用户名（离线恢复回显，审计 C#9）；无记录返回空串。
  QString username() const;
  // 删除当前 provider 的会话行。
  void clear();

 private:
  SecureStorage* storage_ = nullptr;
  SqliteStore* store_ = nullptr;
  QString providerId_ = QStringLiteral("leetcode-cn");
};

}  // namespace lc
}  // namespace alg
