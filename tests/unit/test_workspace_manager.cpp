#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QVariant>

#include <gtest/gtest.h>

#include "common/test_case.h"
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
  d.metaData =
      "{\"name\":\"twoSum\",\"params\":[{\"name\":\"nums\",\"type\":\"integer[]\"},"
      "{\"name\":\"target\",\"type\":\"integer\"}],\"return\":{\"type\":\"integer[]\"}}";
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

TEST(WorkspaceManagerTest, WritesAllExamplesWithExpectedOutputs) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("ws_test.db")));

  ProblemDetail d = makeDetail("two-sum");
  d.examples = {
      {"[2,7,11,15]\n9", "[0,1]"},
      {"[3,2,4]\n6", "[1,2]"},
      {"[3,3]\n6", "[0,1]"},
  };
  WorkspaceManager manager(&store, dir.path());
  const auto ws = manager.createWorkspace(d);
  ASSERT_TRUE(ws.isValid());

  EXPECT_TRUE(readFile(manager.testsDir(ws) + "/case_001.in").startsWith("[2,7,11,15]"));
  EXPECT_EQ(readFile(manager.testsDir(ws) + "/case_001.out").trimmed(), "[0,1]");
  EXPECT_TRUE(readFile(manager.testsDir(ws) + "/case_002.in").startsWith("[3,2,4]"));
  EXPECT_EQ(readFile(manager.testsDir(ws) + "/case_002.out").trimmed(), "[1,2]");
  EXPECT_TRUE(readFile(manager.testsDir(ws) + "/case_003.in").startsWith("[3,3]"));
  EXPECT_EQ(readFile(manager.testsDir(ws) + "/case_003.out").trimmed(), "[0,1]");
  EXPECT_TRUE(QFileInfo::exists(manager.testsDir(ws) + "/case_003.meta.json"));
}

TEST(WorkspaceManagerTest, BackfillsEmptyExpectedOutputOnReopen) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("ws_test.db")));

  // 第一次：无 examples（旧行为）→ case_001.out 为空
  WorkspaceManager manager(&store, dir.path());
  const auto ws1 = manager.createWorkspace(makeDetail("two-sum"));
  EXPECT_TRUE(QFileInfo::exists(manager.testsDir(ws1) + "/case_001.out"));
  EXPECT_TRUE(readFile(manager.testsDir(ws1) + "/case_001.out").trimmed().isEmpty());

  // 第二次：详情带期望输出 → 空 .out 被回填，.in 不被覆盖
  ProblemDetail d = makeDetail("two-sum");
  d.examples = {{"[2,7,11,15]\n9", "[0,1]"}};
  const auto ws2 = manager.createWorkspace(d);
  EXPECT_EQ(readFile(manager.testsDir(ws2) + "/case_001.in").trimmed(), "[2,7,11,15]\n9");
  EXPECT_EQ(readFile(manager.testsDir(ws2) + "/case_001.out").trimmed(), "[0,1]");
}

TEST(WorkspaceManagerTest, CustomInputDraftRoundTrip) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("ws_test.db")));

  WorkspaceManager manager(&store, dir.path());
  const auto ws = manager.createWorkspace(makeDetail("two-sum"));
  ASSERT_TRUE(ws.isValid());
  const QString draft = QStringLiteral("第一行 = [1, 2]\n第二行 = 3 \n\n");

  EXPECT_TRUE(manager.loadCustomInput(ws).isEmpty());
  ASSERT_TRUE(manager.saveCustomInput(ws, draft));
  EXPECT_TRUE(QFileInfo::exists(ws.path + "/custom_input.txt"));
  EXPECT_EQ(manager.loadCustomInput(ws), draft);

  // 空草稿也要真实覆盖；工作区文件不能混入 tests/ 的批量扫描。
  ASSERT_TRUE(manager.saveCustomInput(ws, QString()));
  EXPECT_TRUE(manager.loadCustomInput(ws).isEmpty());
  EXPECT_FALSE(QFileInfo::exists(manager.testsDir(ws) + "/custom_input.txt"));
  EXPECT_FALSE(manager.saveCustomInput(Workspace{}, draft));
}

TEST(WorkspaceManagerTest, CustomCaseCrudRoundtrip) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("ws_test.db")));

  WorkspaceManager manager(&store, dir.path());
  const auto ws = manager.createWorkspace(makeDetail("two-sum"));
  const int wsId = manager.workspaceDbId("1");
  EXPECT_GE(wsId, 1);

  // 初始：sample 用例（makeDetail 无 examples → sampleTestCase 兜底）
  auto cases = manager.loadCases(ws);
  ASSERT_EQ(cases.size(), 1);
  EXPECT_EQ(cases.at(0).file, "case_001");
  EXPECT_EQ(cases.at(0).source, "sample");
  EXPECT_TRUE(cases.at(0).enabled);

  // 新增自定义用例
  alg::TestCase custom;
  custom.file = manager.nextCaseFile(ws);
  EXPECT_EQ(custom.file, "case_002");
  custom.input = "[3,3]\n6";
  custom.expectedOutput = "[0,1]";
  custom.source = "custom";
  ASSERT_TRUE(manager.saveCase(ws, custom));

  cases = manager.loadCases(ws);
  ASSERT_EQ(cases.size(), 2);
  EXPECT_EQ(cases.at(1).file, "case_002");
  EXPECT_EQ(cases.at(1).input.trimmed(), "[3,3]\n6");
  EXPECT_EQ(cases.at(1).expectedOutput.trimmed(), "[0,1]");
  EXPECT_TRUE(cases.at(1).enabled);

  // 覆盖编辑
  custom.expectedOutput = "[1,0]";
  ASSERT_TRUE(manager.saveCase(ws, custom));
  cases = manager.loadCases(ws);
  ASSERT_EQ(cases.size(), 2);
  EXPECT_EQ(cases.at(1).expectedOutput.trimmed(), "[1,0]");

  // 表索引同步（TDD 8.2：test_case 表为 UI 索引）
  QSqlQuery query(store.database());
  query.prepare(
      QStringLiteral("SELECT COUNT(*) FROM test_case WHERE workspace_id = ? AND file_name = ?"));
  query.addBindValue(wsId);
  query.addBindValue("case_002");
  ASSERT_TRUE(query.exec());
  ASSERT_TRUE(query.next());
  EXPECT_EQ(query.value(0).toInt(), 1);
}

TEST(WorkspaceManagerTest, DisableCaseRenamesFile) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("ws_test.db")));

  WorkspaceManager manager(&store, dir.path());
  const auto ws = manager.createWorkspace(makeDetail("two-sum"));
  alg::TestCase custom;
  custom.file = "case_002";
  custom.input = "[3,3]\n6";
  custom.expectedOutput = "[0,1]";
  ASSERT_TRUE(manager.saveCase(ws, custom));

  // 停用 → .in 改名 .in.disabled（驱动批量扫描只认 *.in）
  ASSERT_TRUE(manager.setCaseEnabled(ws, "case_002", false));
  EXPECT_FALSE(QFileInfo::exists(manager.testsDir(ws) + "/case_002.in"));
  EXPECT_TRUE(QFileInfo::exists(manager.testsDir(ws) + "/case_002.in.disabled"));
  auto cases = manager.loadCases(ws);
  ASSERT_EQ(cases.size(), 2);
  const auto& disabled =
      cases.at(0).file == "case_002" ? cases.at(0) : cases.at(1);
  EXPECT_FALSE(disabled.enabled);

  // 恢复启用 → 改回 .in
  ASSERT_TRUE(manager.setCaseEnabled(ws, "case_002", true));
  EXPECT_TRUE(QFileInfo::exists(manager.testsDir(ws) + "/case_002.in"));
  EXPECT_FALSE(QFileInfo::exists(manager.testsDir(ws) + "/case_002.in.disabled"));
  cases = manager.loadCases(ws);
  const auto& enabled = cases.at(0).file == "case_002" ? cases.at(0) : cases.at(1);
  EXPECT_TRUE(enabled.enabled);
}

TEST(WorkspaceManagerTest, DisabledSampleCaseNotRecreatedOnReopen) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("ws_test.db")));

  ProblemDetail d = makeDetail("two-sum");
  d.examples = {{"[2,7,11,15]\n9", "[0,1]"}};
  WorkspaceManager manager(&store, dir.path());
  const auto ws = manager.createWorkspace(d);
  ASSERT_TRUE(manager.setCaseEnabled(ws, "case_001", false));

  // 重新打开（createWorkspace 复用）：停用的示例用例不得被重建为 .in
  const auto ws2 = manager.createWorkspace(d);
  EXPECT_FALSE(QFileInfo::exists(manager.testsDir(ws2) + "/case_001.in"));
  EXPECT_TRUE(QFileInfo::exists(manager.testsDir(ws2) + "/case_001.in.disabled"));
  // 停用期间期望输出仍被回填，启用后即可比对
  EXPECT_EQ(readFile(manager.testsDir(ws2) + "/case_001.out").trimmed(), "[0,1]");
  const auto cases = manager.loadCases(ws2);
  ASSERT_EQ(cases.size(), 1);
  EXPECT_FALSE(cases.at(0).enabled);
}

TEST(WorkspaceManagerTest, RepairsConflictingCaseFilesByMetaAuthority) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("ws_test.db")));

  WorkspaceManager manager(&store, dir.path());
  const auto ws = manager.createWorkspace(makeDetail("two-sum"));
  // 模拟历史损坏：meta enabled=false 但 .in 与 .in.disabled 并存
  //（停用后旧版本 writeSampleCase 曾重建 .in）
  QFile m(manager.testsDir(ws) + "/case_001.meta.json");
  ASSERT_TRUE(m.open(QIODevice::WriteOnly));
  m.write("{\"source\":\"sample\",\"enabled\":false}");
  m.close();
  QFile f(manager.testsDir(ws) + "/case_001.in.disabled");
  ASSERT_TRUE(f.open(QIODevice::WriteOnly));
  f.write("[2,7,11,15]\n9\n");
  f.close();

  const auto cases = manager.loadCases(ws);
  ASSERT_EQ(cases.size(), 1);
  EXPECT_FALSE(cases.at(0).enabled);          // meta enabled=false 为权威
  EXPECT_TRUE(QFileInfo::exists(manager.testsDir(ws) + "/case_001.in.disabled"));
  EXPECT_FALSE(QFileInfo::exists(manager.testsDir(ws) + "/case_001.in"));  // 矛盾 .in 已修复
}

TEST(WorkspaceManagerTest, DeleteCaseRemovesFilesAndRow) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("ws_test.db")));

  WorkspaceManager manager(&store, dir.path());
  const auto ws = manager.createWorkspace(makeDetail("two-sum"));
  const int wsId = manager.workspaceDbId("1");
  alg::TestCase custom;
  custom.file = "case_002";
  custom.input = "[3,3]\n6";
  custom.expectedOutput = "[0,1]";
  ASSERT_TRUE(manager.saveCase(ws, custom));

  ASSERT_TRUE(manager.deleteCase(ws, "case_002"));
  EXPECT_FALSE(QFileInfo::exists(manager.testsDir(ws) + "/case_002.in"));
  EXPECT_FALSE(QFileInfo::exists(manager.testsDir(ws) + "/case_002.out"));
  EXPECT_FALSE(QFileInfo::exists(manager.testsDir(ws) + "/case_002.meta.json"));
  const auto cases = manager.loadCases(ws);
  ASSERT_EQ(cases.size(), 1);
  EXPECT_EQ(cases.at(0).file, "case_001");

  QSqlQuery query(store.database());
  query.prepare(
      QStringLiteral("SELECT COUNT(*) FROM test_case WHERE workspace_id = ? AND file_name = ?"));
  query.addBindValue(wsId);
  query.addBindValue("case_002");
  ASSERT_TRUE(query.exec());
  ASSERT_TRUE(query.next());
  EXPECT_EQ(query.value(0).toInt(), 0);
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
  EXPECT_EQ(meta.value("templateVersion").toInt(), 2);  // v2：驱动含 --case 单用例分支
}

TEST(WorkspaceManagerTest, GeneratesDriverAndCopiesLcSupport) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("ws_test.db")));

  WorkspaceManager manager(&store, dir.path());
  const auto ws = manager.createWorkspace(makeDetail("two-sum"));
  ASSERT_TRUE(ws.isValid());

  // TDD 6.4.2：选题自动生成 main.cpp（签名驱动）+ 分发 lc_support.h / algoide_stl.h
  const QString mainCpp = readFile(ws.path + "/main.cpp");
  EXPECT_TRUE(mainCpp.contains("lc::CaseReader"));
  EXPECT_TRUE(mainCpp.contains("twoSum"));
  EXPECT_TRUE(mainCpp.contains("#include \"solution.cpp\""));
  EXPECT_TRUE(QFileInfo::exists(ws.path + "/lc_support.h"));
  EXPECT_TRUE(QFileInfo::exists(ws.path + "/algoide_stl.h"));
  EXPECT_TRUE(readFile(ws.path + "/algoide_stl.h").contains("using namespace std"));
  EXPECT_EQ(ws.mode, "auto");
}

TEST(WorkspaceManagerTest, RefreshesStaleLcSupportHeader) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("ws_test.db")));

  WorkspaceManager manager(&store, dir.path());
  const auto ws = manager.createWorkspace(makeDetail("two-sum"));

  // 模拟应用升级前旧工作区残留的旧版 lc_support.h（驱动新模板引用其新 API）
  QFile stale(ws.path + "/lc_support.h");
  ASSERT_TRUE(stale.open(QIODevice::WriteOnly | QIODevice::Truncate));
  stale.write("// stale lc_support.h\n");
  stale.close();

  // 重新打开 → 按内容比对刷新为随包版本（含 readFromStream）
  const auto ws2 = manager.createWorkspace(makeDetail("two-sum"));
  EXPECT_TRUE(readFile(ws2.path + "/lc_support.h").contains("readFromStream"));
}

TEST(WorkspaceManagerTest, ManualModeFallbackWhenMetadataInvalid) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("ws_test.db")));

  ProblemDetail d = makeDetail("manual-fallback");
  d.metaData.clear();  // 无 metaData → 生成器回退 Manual Mode
  WorkspaceManager manager(&store, dir.path());
  const auto ws = manager.createWorkspace(d);
  ASSERT_TRUE(ws.isValid());

  EXPECT_TRUE(readFile(ws.path + "/main.cpp").contains("Manual Mode"));
  EXPECT_EQ(ws.mode, "manual");
  const QJsonObject meta =
      QJsonDocument::fromJson(readFile(ws.path + "/metadata.json").toUtf8()).object();
  EXPECT_EQ(meta.value("mode").toString(), "manual");
}

TEST(WorkspaceManagerTest, DoesNotOverwriteUserMainCpp) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("ws_test.db")));

  WorkspaceManager manager(&store, dir.path());
  const auto ws = manager.createWorkspace(makeDetail("two-sum"));

  QFile f(ws.path + "/main.cpp");
  ASSERT_TRUE(f.open(QIODevice::WriteOnly | QIODevice::Append));
  f.write("\n// user driver edit\n");
  f.close();

  const auto ws2 = manager.createWorkspace(makeDetail("two-sum"));
  EXPECT_TRUE(readFile(ws2.path + "/main.cpp").contains("user driver edit"));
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

TEST(WorkspaceManagerTest, DriverTemplateUpgradeRegeneratesUnmodifiedMainCpp) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("ws_test.db")));

  WorkspaceManager manager(&store, dir.path());
  const auto ws = manager.createWorkspace(makeDetail("two-sum"));
  // 当前模板 v2：metadata 记录 templateVersion + driverHash
  QJsonObject meta =
      QJsonDocument::fromJson(readFile(ws.path + "/metadata.json").toUtf8()).object();
  EXPECT_EQ(meta.value("templateVersion").toInt(), 2);
  EXPECT_FALSE(meta.value("driverHash").toString().isEmpty());

  // 模拟旧版本工作区：templateVersion 回落 v1 且无 driverHash（旧实现未记录）
  meta.insert("templateVersion", 1);
  meta.remove("driverHash");
  QFile f(ws.path + "/metadata.json");
  ASSERT_TRUE(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
  f.write(QJsonDocument(meta).toJson(QJsonDocument::Indented));
  f.close();

  // 重新打开 → 驱动按新模板重生成（--case 分支），metadata 回升 v2
  const auto ws2 = manager.createWorkspace(makeDetail("two-sum"));
  EXPECT_TRUE(readFile(ws2.path + "/main.cpp").contains("--case"));
  meta = QJsonDocument::fromJson(readFile(ws2.path + "/metadata.json").toUtf8()).object();
  EXPECT_EQ(meta.value("templateVersion").toInt(), 2);
  EXPECT_FALSE(meta.value("driverHash").toString().isEmpty());
}

TEST(WorkspaceManagerTest, DriverTemplateUpgradeKeepsUserEditedMainCpp) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("ws_test.db")));

  WorkspaceManager manager(&store, dir.path());
  const auto ws = manager.createWorkspace(makeDetail("two-sum"));

  // 用户在自动生成的 main.cpp 上做了修改，随后模板版本回退模拟升级场景
  QFile f(ws.path + "/main.cpp");
  ASSERT_TRUE(f.open(QIODevice::WriteOnly | QIODevice::Append));
  f.write("\n// my debug edit\n");
  f.close();
  QJsonObject meta =
      QJsonDocument::fromJson(readFile(ws.path + "/metadata.json").toUtf8()).object();
  meta.insert("templateVersion", 1);  // 旧版本号（保留 driverHash）
  QFile m(ws.path + "/metadata.json");
  ASSERT_TRUE(m.open(QIODevice::WriteOnly | QIODevice::Truncate));
  m.write(QJsonDocument(meta).toJson(QJsonDocument::Indented));
  m.close();

  // 重新打开 → 内容与快照不一致（用户已修改）→ 不覆盖
  const auto ws2 = manager.createWorkspace(makeDetail("two-sum"));
  EXPECT_TRUE(readFile(ws2.path + "/main.cpp").contains("my debug edit"));
}
