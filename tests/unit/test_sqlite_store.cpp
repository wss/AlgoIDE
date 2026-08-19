#include <QCoreApplication>
#include <QDir>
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

TEST(SqliteStoreTest, DefaultPathUsesApplicationDir) {
  const QString path = alg::SqliteStore::defaultPath();
  EXPECT_FALSE(path.isEmpty());
  EXPECT_TRUE(path.endsWith("algoide.db"));
  EXPECT_EQ(path, QDir(QCoreApplication::applicationDirPath()).filePath("algoide.db"));
}

TEST(SqliteStoreTest, OpenMigratesLegacyAppDataDatabase) {
  QTemporaryDir appDataDir;
  QTemporaryDir targetDir;
  ASSERT_TRUE(appDataDir.isValid());
  ASSERT_TRUE(targetDir.isValid());

  const QByteArray oldAppData = qgetenv("APPDATA");
  struct AppDataGuard {
    QByteArray value;
    ~AppDataGuard() {
      if (value.isEmpty())
        qunsetenv("APPDATA");
      else
        qputenv("APPDATA", value);
    }
  } guard{oldAppData};
  qputenv("APPDATA", appDataDir.path().toUtf8());

  const QString legacyDir = QDir(appDataDir.path()).filePath("AlgoIDE");
  ASSERT_TRUE(QDir().mkpath(legacyDir));
  const QString legacyPath = QDir(legacyDir).filePath("algoide.db");
  {
    alg::SqliteStore seed;
    ASSERT_TRUE(seed.open(legacyPath));
    ASSERT_TRUE(seed.exec("INSERT INTO settings(key, value) VALUES('legacy', 'copied')"));
  }

  const QString migratedPath = QDir(targetDir.path()).filePath("algoide.db");
  alg::SqliteStore migrated;
  ASSERT_TRUE(migrated.open(migratedPath));
  EXPECT_TRUE(QFileInfo::exists(migratedPath));

  QSqlQuery query(migrated.database());
  ASSERT_TRUE(query.exec("SELECT value FROM settings WHERE key='legacy'"));
  ASSERT_TRUE(query.next());
  EXPECT_EQ(query.value(0).toString(), "copied");
}

TEST(SqliteStoreTest, RejectInvalidPath) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  // 目标目录不存在 → 打开失败。
  EXPECT_FALSE(store.open(dir.filePath("missing/x.db")));
  EXPECT_FALSE(store.isOpen());
}
