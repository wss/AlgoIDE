#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <gtest/gtest.h>

#include "core/workspace_manager.h"
#include "infra/sqlite_store.h"

namespace {

using alg::CodeSnippet;
using alg::ProblemDetail;
using alg::SqliteStore;
using alg::Workspace;
using alg::WorkspaceManager;

ProblemDetail makeDetail(const QString& slug) {
  ProblemDetail d;
  d.questionId = "1";
  d.frontendId = "1";
  d.title = "Two Sum";
  d.titleSlug = slug;
  d.difficulty = "Easy";
  d.sampleTestCase = "[2,7,11,15]\n9";
  d.metaData = "{\"name\":\"twoSum\"}";
  CodeSnippet s;
  s.lang = "C++";
  s.langSlug = "cpp";
  s.code = "class Solution {\npublic:\n    vector<int> twoSum(...) {}\n};\n";
  d.codeSnippets = {s};
  return d;
}

QString readFile(const QString& path) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) return {};
  return QString::fromUtf8(f.readAll());
}

}  // namespace

TEST(WorkspaceManagerTest, CreateWorkspaceCreatesLayout) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("ws_test.db")));

  WorkspaceManager manager(&store, dir.path());
  const auto ws = manager.createWorkspace(makeDetail("two-sum"));
  ASSERT_TRUE(ws.isValid());

  EXPECT_TRUE(QDir(ws.path).exists());
  EXPECT_TRUE(QDir(manager.testsDir(ws)).exists());
  EXPECT_TRUE(QDir(manager.buildDir(ws)).exists());
  EXPECT_TRUE(readFile(manager.solutionPath(ws)).contains("class Solution"));
  EXPECT_TRUE(readFile(manager.testsDir(ws) + "/case_001.in").startsWith("[2,7,11,15]"));
  EXPECT_TRUE(QFileInfo::exists(manager.testsDir(ws) + "/case_001.meta.json"));

  const QJsonObject meta =
      QJsonDocument::fromJson(readFile(ws.path + "/metadata.json").toUtf8()).object();
  EXPECT_EQ(meta.value("titleSlug").toString(), "two-sum");
  EXPECT_EQ(meta.value("provider").toString(), "leetcode-cn");
  EXPECT_EQ(meta.value("language").toString(), "cpp");
  EXPECT_EQ(meta.value("mode").toString(), "auto");
  EXPECT_EQ(meta.value("templateVersion").toInt(), 1);
}

TEST(WorkspaceManagerTest, RecreateDoesNotOverwriteUserCode) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("ws_test.db")));

  WorkspaceManager manager(&store, dir.path());
  const auto ws = manager.createWorkspace(makeDetail("two-sum"));
  const QString solution = manager.solutionPath(ws);

  // 模拟用户编辑
  QFile f(solution);
  ASSERT_TRUE(f.open(QIODevice::WriteOnly | QIODevice::Append));
  f.write("\n// user edit\n");
  f.close();

  const auto ws2 = manager.createWorkspace(makeDetail("two-sum"));
  EXPECT_EQ(ws2.path, ws.path);
  EXPECT_TRUE(readFile(solution).contains("user edit"));
}

TEST(WorkspaceManagerTest, OpenWorkspaceRoundTripPersistsInDb) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  const QString dbPath = dir.filePath("ws_test.db");

  {
    SqliteStore store;
    ASSERT_TRUE(store.open(dbPath));
    WorkspaceManager manager(&store, dir.path());
    const auto ws = manager.createWorkspace(makeDetail("two-sum"));
    ASSERT_TRUE(ws.isValid());

    Workspace opened;
    EXPECT_TRUE(manager.openWorkspace("two-sum", &opened));
    EXPECT_EQ(opened.path, ws.path);
    EXPECT_EQ(opened.mode, "auto");
  }

  // 新实例（模拟重启）：workspace 表持久化，无需重走创建流程。
  SqliteStore store2;
  ASSERT_TRUE(store2.open(dbPath));
  WorkspaceManager manager2(&store2, dir.path());
  Workspace opened2;
  EXPECT_TRUE(manager2.openWorkspace("two-sum", &opened2));
  EXPECT_EQ(opened2.problemId, "1");
  EXPECT_EQ(opened2.titleSlug, "two-sum");

  Workspace missing;
  EXPECT_FALSE(manager2.openWorkspace("nope", &missing));
  EXPECT_FALSE(manager2.exists("nope"));
}
