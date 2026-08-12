#include <QSignalSpy>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QVariant>

#include <gtest/gtest.h>

#include "core/session_manager.h"
#include "infra/secure_storage.h"
#include "infra/sqlite_store.h"

namespace {

struct SessionFixture {
  QTemporaryDir dir;
  alg::SqliteStore store;
  alg::SecureStorage storage;

  bool init() { return dir.isValid() && store.open(dir.filePath("session_test.db")); }
};

}  // namespace

TEST(SessionManagerTest, RejectsMalformedCookie) {
  SessionFixture fx;
  ASSERT_TRUE(fx.init());
  alg::SessionManager manager(&fx.storage, &fx.store);

  QString error;
  EXPECT_FALSE(manager.setPendingCookie("no-equals-here", &error));
  EXPECT_TRUE(error.contains("格式"));
  EXPECT_FALSE(manager.setPendingCookie("", &error));
  EXPECT_FALSE(manager.hasValidSession());
}

TEST(SessionManagerTest, ImportPersistsAndRestores) {
  SessionFixture fx;
  ASSERT_TRUE(fx.init());
  {
    alg::SessionManager manager(&fx.storage, &fx.store);
    QString error;
    ASSERT_TRUE(manager.setPendingCookie("LEETCODE_SESSION=abc; csrftoken=xyz", &error))
        << error.toStdString();
    ASSERT_TRUE(manager.commitPending("algoide-user", &error)) << error.toStdString();
    EXPECT_TRUE(manager.hasValidSession());
    EXPECT_EQ(manager.username(), "algoide-user");
    EXPECT_EQ(manager.sessionCookie(), "LEETCODE_SESSION=abc; csrftoken=xyz");
    EXPECT_TRUE(manager.pendingCookie().isEmpty());
  }

  alg::SessionManager restored(&fx.storage, &fx.store);
  ASSERT_TRUE(restored.restore());
  EXPECT_TRUE(restored.hasValidSession());
  EXPECT_EQ(restored.sessionCookie(), "LEETCODE_SESSION=abc; csrftoken=xyz");

  restored.clearSession();
  EXPECT_FALSE(restored.hasValidSession());

  QSqlQuery query(fx.store.database());
  ASSERT_TRUE(query.exec("SELECT COUNT(*) FROM session"));
  ASSERT_TRUE(query.next());
  EXPECT_EQ(query.value(0).toInt(), 0);
}

TEST(SessionManagerTest, DiscardPendingKeepsActiveSession) {
  SessionFixture fx;
  ASSERT_TRUE(fx.init());
  alg::SessionManager manager(&fx.storage, &fx.store);

  ASSERT_TRUE(manager.importSession("LEETCODE_SESSION=old", nullptr));
  ASSERT_TRUE(manager.setPendingCookie("LEETCODE_SESSION=new", nullptr));
  EXPECT_EQ(manager.sessionCookie(), "LEETCODE_SESSION=new");
  manager.discardPending();
  EXPECT_EQ(manager.sessionCookie(), "LEETCODE_SESSION=old");
}

TEST(SessionManagerTest, MarkExpiredClearsAndEmits) {
  SessionFixture fx;
  ASSERT_TRUE(fx.init());
  alg::SessionManager manager(&fx.storage, &fx.store);
  ASSERT_TRUE(manager.importSession("LEETCODE_SESSION=abc", nullptr));

  QSignalSpy spy(&manager, &alg::SessionManager::sessionExpired);
  manager.markSessionExpired();

  EXPECT_FALSE(manager.hasValidSession());
  EXPECT_TRUE(manager.sessionCookie().isEmpty());
  EXPECT_EQ(spy.count(), 1);
}
