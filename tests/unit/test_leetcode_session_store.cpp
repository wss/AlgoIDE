#include <gtest/gtest.h>

#include <QSqlQuery>
#include <QTemporaryDir>
#include <QVariant>

#include "infra/secure_storage.h"
#include "infra/sqlite_store.h"
#include "providers/leetcode/leetcode_cookie.h"
#include "providers/leetcode/leetcode_session_store.h"

using namespace alg;
using namespace alg::lc;

namespace {

struct StoreEnv {
  QTemporaryDir dir;
  SqliteStore store;
  SecureStorage storage;

  StoreEnv() { EXPECT_TRUE(store.open(dir.filePath(QStringLiteral("sess.db")))); }
};

LeetCodeCookie makeCookie(const QString& name) {
  LeetCodeCookie c;
  c.name = name;
  c.value = QStringLiteral("secret-value");
  c.domain = QStringLiteral("leetcode.cn");
  c.path = QStringLiteral("/");
  c.secure = true;
  c.httpOnly = true;
  return c;
}

}  // namespace

// 会话持久化（Phase 8）：DPAPI 加密落库 / 恢复 / 清除 / 旧格式迁移
TEST(LeetCodeSessionStore, SaveLoadRoundTrip) {
  StoreEnv env;
  LeetCodeSessionStore sessionStore(&env.storage, &env.store);

  const QList<LeetCodeCookie> cookies = {makeCookie(QStringLiteral("LEETCODE_SESSION")),
                                         makeCookie(QStringLiteral("csrftoken"))};
  ASSERT_TRUE(sessionStore.save(cookies));

  const QList<LeetCodeCookie> loaded = sessionStore.load();
  EXPECT_EQ(loaded, cookies);
}

TEST(LeetCodeSessionStore, SaveRequiresEnabledStore) {
  StoreEnv env;

  LeetCodeSessionStore withoutStorage(nullptr, &env.store);
  EXPECT_FALSE(withoutStorage.save({makeCookie(QStringLiteral("a"))}));
  EXPECT_TRUE(withoutStorage.load().isEmpty());

  LeetCodeSessionStore withoutStore(&env.storage, nullptr);
  EXPECT_FALSE(withoutStore.save({makeCookie(QStringLiteral("a"))}));
  EXPECT_TRUE(withoutStore.load().isEmpty());
}

TEST(LeetCodeSessionStore, ClearRemovesRow) {
  StoreEnv env;
  LeetCodeSessionStore sessionStore(&env.storage, &env.store);
  ASSERT_TRUE(sessionStore.save({makeCookie(QStringLiteral("LEETCODE_SESSION"))}));

  sessionStore.clear();
  EXPECT_TRUE(sessionStore.load().isEmpty());

  QSqlQuery count(env.store.database());
  count.prepare(QStringLiteral("SELECT COUNT(*) FROM session WHERE provider_id = ?"));
  count.addBindValue(QStringLiteral("leetcode-cn"));
  ASSERT_TRUE(count.exec());
  ASSERT_TRUE(count.next());
  EXPECT_EQ(count.value(0).toInt(), 0);
}

TEST(LeetCodeSessionStore, LegacyPlainCookieRowIsRejectedAndCleared) {
  StoreEnv env;
  // 模拟旧版（桥页面 + 粘贴）明文 "k=v; k2=v2" 落库，用当前 DPAPI 加密写入
  QSqlQuery insert(env.store.database());
  insert.prepare(
      QStringLiteral("INSERT INTO session(provider_id, encrypted_data, expires_at, created_at)"
                     " VALUES(?, ?, NULL, ?)"));
  insert.addBindValue(QStringLiteral("leetcode-cn"));
  insert.addBindValue(env.storage.encrypt("LEETCODE_SESSION=abc; csrftoken=xyz"));
  insert.addBindValue(QStringLiteral("2026-01-01T00:00:00.000Z"));
  ASSERT_TRUE(insert.exec());

  LeetCodeSessionStore sessionStore(&env.storage, &env.store);
  EXPECT_TRUE(sessionStore.load().isEmpty());  // 非本格式 → 视为无效会话

  // 无效行已被清除（下次启动不再重复报错）
  QSqlQuery count(env.store.database());
  count.prepare(QStringLiteral("SELECT COUNT(*) FROM session WHERE provider_id = ?"));
  count.addBindValue(QStringLiteral("leetcode-cn"));
  ASSERT_TRUE(count.exec());
  ASSERT_TRUE(count.next());
  EXPECT_EQ(count.value(0).toInt(), 0);
}

TEST(LeetCodeSessionStore, CorruptBlobIsRejectedAndCleared) {
  StoreEnv env;
  QSqlQuery insert(env.store.database());
  insert.prepare(
      QStringLiteral("INSERT INTO session(provider_id, encrypted_data, expires_at, created_at)"
                     " VALUES(?, ?, NULL, ?)"));
  insert.addBindValue(QStringLiteral("leetcode-cn"));
  insert.addBindValue(QByteArray::fromHex("deadbeef"));  // 非 DPAPI 密文
  insert.addBindValue(QStringLiteral("2026-01-01T00:00:00.000Z"));
  ASSERT_TRUE(insert.exec());

  LeetCodeSessionStore sessionStore(&env.storage, &env.store);
  EXPECT_TRUE(sessionStore.load().isEmpty());
}
