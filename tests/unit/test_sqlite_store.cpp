#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QVariant>

#include <gtest/gtest.h>

#include "infra/sqlite_store.h"

TEST(SqliteStoreTest, OpenCreatesSchemaAndPersists) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  const QString dbPath = dir.filePath("algoide_test.db");

  {
    alg::SqliteStore store;
    ASSERT_TRUE(store.open(dbPath));
    ASSERT_TRUE(store.isOpen());
    EXPECT_EQ(store.path(), dbPath);

    const QStringList tables = store.database().tables();
    EXPECT_TRUE(tables.contains("settings"));
    EXPECT_TRUE(tables.contains("session"));
    EXPECT_TRUE(tables.contains("problem_cache"));
    EXPECT_TRUE(tables.contains("workspace"));
    EXPECT_TRUE(tables.contains("test_case"));
    EXPECT_TRUE(tables.contains("submission"));

    EXPECT_TRUE(store.exec("INSERT INTO settings(key, value) VALUES('k', 'v')"));
  }

  alg::SqliteStore reopened;
  ASSERT_TRUE(reopened.open(dbPath));
  QSqlQuery query(reopened.database());
  ASSERT_TRUE(query.exec("SELECT value FROM settings WHERE key='k'"));
  ASSERT_TRUE(query.next());
  EXPECT_EQ(query.value(0).toString(), "v");
}

TEST(SqliteStoreTest, DefaultPathUsesAppData) {
  const QString path = alg::SqliteStore::defaultPath();
  EXPECT_FALSE(path.isEmpty());
  EXPECT_TRUE(path.endsWith("algoide.db"));
}

TEST(SqliteStoreTest, RejectInvalidPath) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  // 目标目录不存在 → 打开失败。
  EXPECT_FALSE(store.open(dir.filePath("missing/x.db")));
  EXPECT_FALSE(store.isOpen());
}
