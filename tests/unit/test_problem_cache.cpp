#include <QDateTime>
#include <QTemporaryDir>

#include <gtest/gtest.h>

#include "core/problem_cache.h"
#include "infra/sqlite_store.h"

namespace {

using alg::CodeSnippet;
using alg::Problem;
using alg::ProblemCache;
using alg::ProblemDetail;
using alg::ProblemTag;
using alg::SqliteStore;

Problem makeProblem(const QString& id, const QString& slug) {
  Problem p;
  p.frontendId = id;
  p.title = slug;
  p.titleCn = QStringLiteral("中文题%1").arg(id);  // cn 中文标题
  p.titleSlug = slug;
  p.difficulty = "Easy";
  ProblemTag t;
  t.slug = "array";
  t.name = "Array";
  p.tags = {t};
  return p;
}

ProblemDetail makeDetail(const QString& slug) {
  ProblemDetail d;
  d.questionId = "1";
  d.frontendId = "1";
  d.title = "Two Sum";
  d.titleSlug = slug;
  d.translatedTitle = "两数之和";
  d.difficulty = "Easy";
  d.content = "<p>英文描述</p>";
  d.translatedContent = "<p>中文描述</p>";
  d.sampleTestCase = "[1,2]\n3";
  d.metaData = "{\"name\":\"twoSum\"}";
  CodeSnippet s;
  s.lang = "C++";
  s.langSlug = "cpp";
  s.code = "class Solution {};";
  d.codeSnippets = {s};
  ProblemTag t;
  t.slug = "array";
  t.name = "Array";
  d.tags = {t};
  return d;
}

}  // namespace

TEST(ProblemCacheTest, PutListAndListRoundtrip) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("cache_test.db")));

  ProblemCache cache(&store);
  EXPECT_TRUE(cache.putList({makeProblem("1", "two-sum"), makeProblem("2", "add-two-numbers")}));
  const auto problems = cache.list();
  ASSERT_EQ(problems.size(), 2);
  EXPECT_EQ(problems.at(0).titleSlug, "two-sum");
  EXPECT_EQ(problems.at(0).frontendId, "1");
  EXPECT_EQ(problems.at(0).titleCn, QStringLiteral("中文题1"));  // title_cn 列落库
  ASSERT_EQ(problems.at(0).tags.size(), 1);
  EXPECT_EQ(problems.at(0).tags.at(0).slug, "array");
}

TEST(ProblemCacheTest, ListFreshnessFollowsFetchedAt) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("cache_test.db")));

  ProblemCache cache(&store);
  EXPECT_TRUE(cache.putList({makeProblem("1", "two-sum")}));
  EXPECT_TRUE(cache.isListFresh());

  // 人为把列表刷新时间改成 25 小时前 → 过期（v2 freshness 键）。
  ASSERT_TRUE(
      store.exec("UPDATE settings SET value='2020-01-01T00:00:00.000Z' "
                 "WHERE key='problem_list_fetched_at_v2'"));
  EXPECT_FALSE(cache.isListFresh());
}

TEST(ProblemCacheTest, DetailRoundtripPreservesFields) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("cache_test.db")));

  ProblemCache cache(&store);
  EXPECT_TRUE(cache.putDetail(makeDetail("two-sum")));
  EXPECT_TRUE(cache.hasDetail("two-sum"));
  EXPECT_TRUE(cache.isDetailFresh("two-sum"));

  const auto d = cache.detail("two-sum");
  ASSERT_TRUE(d.isValid());
  EXPECT_EQ(d.frontendId, "1");
  EXPECT_EQ(d.translatedContent, "<p>中文描述</p>");
  EXPECT_EQ(d.sampleTestCase, "[1,2]\n3");
  EXPECT_TRUE(d.metaData.contains("twoSum"));
  ASSERT_EQ(d.codeSnippets.size(), 1);
  EXPECT_EQ(d.codeSnippets.at(0).langSlug, "cpp");
  ASSERT_EQ(d.tags.size(), 1);
  EXPECT_EQ(d.tags.at(0).slug, "array");

  EXPECT_FALSE(cache.detail("missing").isValid());
  EXPECT_FALSE(cache.hasDetail("missing"));
}

TEST(ProblemCacheTest, DetailRoundtripPreservesExamples) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("cache_test.db")));

  ProblemDetail d = makeDetail("two-sum");
  d.examples = {
      {"[2,7,11,15]\n9", "[0,1]"},
      {"[3,2,4]\n6", "[1,2]"},
  };
  ProblemCache cache(&store);
  ASSERT_TRUE(cache.putDetail(d));

  const auto out = cache.detail("two-sum");
  ASSERT_EQ(out.examples.size(), 2);
  EXPECT_EQ(out.examples.at(0).input, "[2,7,11,15]\n9");
  EXPECT_EQ(out.examples.at(0).output, "[0,1]");
  EXPECT_EQ(out.examples.at(1).input, "[3,2,4]\n6");
  EXPECT_EQ(out.examples.at(1).output, "[1,2]");
  // sampleTestCase 重建 = 首组示例输入
  EXPECT_EQ(out.sampleTestCase, "[2,7,11,15]\n9");
}

TEST(ProblemCacheTest, V1ExamplesJsonForcesRefreshOnce) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("cache_test.db")));

  ProblemCache cache(&store);
  ASSERT_TRUE(cache.putDetail(makeDetail("two-sum")));
  EXPECT_TRUE(cache.isDetailFresh("two-sum"));

  // M2 旧数据：v1 格式（纯输入字符串数组，无期望输出）→ 视为过期，触发重拉回填（AC-05）
  ASSERT_TRUE(
      store.exec(QStringLiteral("UPDATE problem_cache SET examples_json='[\"nums = 9\"]'"
                                " WHERE title_slug='two-sum'")));
  EXPECT_FALSE(cache.isDetailFresh("two-sum"));

  // v2 格式（对象数组）即使输出为空也视为已迁移，避免每次打开都刷新
  ASSERT_TRUE(
      store.exec(QStringLiteral("UPDATE problem_cache SET examples_json='[{\"input\":\"nums = 9\","
                                "\"output\":\"\"}]' WHERE title_slug='two-sum'")));
  EXPECT_TRUE(cache.isDetailFresh("two-sum"));
}

TEST(ProblemCacheTest, ListRowIsNotTreatedAsCompleteDetail) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("cache_test.db")));

  ProblemCache cache(&store);
  ASSERT_TRUE(cache.putList({makeProblem("11", "container-with-most-water")}));

  // putList 只写摘要；不得被当成可跳过远端拉取的详情缓存。
  EXPECT_FALSE(cache.hasDetail("container-with-most-water"));
  EXPECT_FALSE(cache.isDetailFresh("container-with-most-water"));
  EXPECT_FALSE(cache.detail("container-with-most-water").isValid());
}

TEST(ProblemCacheTest, ClearRemovesRowsAndFreshness) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("cache_test.db")));

  ProblemCache cache(&store);
  cache.putList({makeProblem("1", "two-sum")});
  cache.putDetail(makeDetail("two-sum"));
  ASSERT_TRUE(cache.clear());

  EXPECT_TRUE(cache.list().isEmpty());
  EXPECT_FALSE(cache.hasDetail("two-sum"));
  EXPECT_FALSE(cache.isListFresh());
}

TEST(ProblemCacheTest, PutListPersistsStatus) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("cache_test.db")));

  Problem p = makeProblem("1", "two-sum");
  p.status = "AC";  // ✅ 已做标记（status 列落库）
  ProblemCache cache(&store);
  ASSERT_TRUE(cache.putList({p}));

  const auto problems = cache.list();
  ASSERT_EQ(problems.size(), 1);
  EXPECT_EQ(problems.at(0).status, QStringLiteral("AC"));
}

TEST(ProblemCacheTest, DetailRoundtripPersistsQuestionId) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("cache_test.db")));

  ProblemDetail d = makeDetail("two-sum");
  d.questionId = "999";  // 真实 questionId 与 frontendId 分离（M1）
  ProblemCache cache(&store);
  ASSERT_TRUE(cache.putDetail(d));

  const auto out = cache.detail("two-sum");
  ASSERT_TRUE(out.isValid());
  EXPECT_EQ(out.questionId, QStringLiteral("999"));
  EXPECT_EQ(out.frontendId, QStringLiteral("1"));
}

TEST(ProblemCacheTest, ListOrdersNumericFirstThenNonNumeric) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("cache_test.db")));

  ProblemCache cache(&store);
  // 乱序写入：数字题号升序在前，"LCP 30" 等非数字题号殿后（M9，与在线 problemIdLess 一致）。
  cache.putList({makeProblem("LCP 30", "lcp"), makeProblem("2", "b"), makeProblem("10", "c"),
                 makeProblem("1", "a")});

  const auto problems = cache.list();
  ASSERT_EQ(problems.size(), 4);
  EXPECT_EQ(problems.at(0).frontendId, QStringLiteral("1"));
  EXPECT_EQ(problems.at(1).frontendId, QStringLiteral("2"));
  EXPECT_EQ(problems.at(2).frontendId, QStringLiteral("10"));
  EXPECT_EQ(problems.at(3).frontendId, QStringLiteral("LCP 30"));
}

TEST(ProblemCacheTest, ListFreshnessRespectsConfiguredMinutes) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("cache_test.db")));

  ProblemCache cache(&store);
  ASSERT_TRUE(cache.putList({makeProblem("1", "two-sum")}));
  EXPECT_TRUE(cache.isListFresh());

  // 将列表刷新时间改为 25 分钟前（默认 24h 间隔仍新鲜）。
  const QString recent = QDateTime::currentDateTimeUtc().addSecs(-25 * 60).toString(
      QStringLiteral("yyyy-MM-ddTHH:mm:ss.zzzZ"));
  ASSERT_TRUE(store.exec(QStringLiteral("UPDATE settings SET value='%1' "
                                        "WHERE key='problem_list_fetched_at_v2'")
                             .arg(recent)));
  EXPECT_TRUE(cache.isListFresh());  // 25 分钟 < 24 小时

  // A-F10：配置新鲜度间隔为 10 分钟 → 25 分钟前过期。
  cache.setListFreshnessMinutes(10);
  EXPECT_FALSE(cache.isListFresh());
}

TEST(ProblemCacheTest, UpdateStatusesBatchUpdatesOnlyStatusColumn) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("cache_test.db")));

  ProblemCache cache(&store);
  Problem a = makeProblem("1", "two-sum");
  a.status = QStringLiteral("AC");
  Problem b = makeProblem("2", "add-two-numbers");
  ASSERT_TRUE(cache.putList({a, b}));

  // V1.9 状态快刷：批量 UPDATE，仅 status 列变化，其余字段保持。
  // 题 1 已是 AC，只有题 2 需要真正写入。
  const QVector<alg::ProblemStatusItem> statuses = {{QStringLiteral("1"), QStringLiteral("AC")},
                                                    {QStringLiteral("2"), QStringLiteral("TRIED")}};
  EXPECT_EQ(cache.updateStatuses(statuses), 1);

  const auto problems = cache.list();
  ASSERT_EQ(problems.size(), 2);
  EXPECT_EQ(problems.at(0).status, QStringLiteral("AC"));
  EXPECT_EQ(problems.at(1).status, QStringLiteral("TRIED"));
  EXPECT_EQ(problems.at(0).titleCn, QStringLiteral("中文题1"));  // 其余字段不受影响

  // 相同快照不重复写库；未知题号也不会被计入变化数。
  EXPECT_EQ(cache.updateStatuses(statuses), 0);
  EXPECT_EQ(cache.updateStatuses({{QStringLiteral("missing"), QStringLiteral("AC")}}), 0);
}

TEST(ProblemCacheTest, PaidOnlyRoundtripBlocksLegacyDetail) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("cache_test.db")));

  Problem p = makeProblem("9001", "member-demo");
  p.paidOnly = true;
  ProblemCache cache(&store);
  ASSERT_TRUE(cache.putList({p, makeProblem("1", "pair-sum")}));
  EXPECT_TRUE(cache.isPaidOnly("member-demo"));
  EXPECT_FALSE(cache.isPaidOnly("pair-sum"));
  EXPECT_FALSE(cache.isPaidOnly("missing"));
  ASSERT_EQ(cache.list().size(), 2);
  EXPECT_TRUE(cache.list().at(1).paidOnly);

  // 模拟旧版本遗留：即使付费题面还在库中，也不得再作为详情读出。
  ASSERT_TRUE(
      store.exec("UPDATE problem_cache SET description='<p>legacy paid text</p>',"
                 " examples_json='[]' WHERE title_slug='member-demo'"));
  EXPECT_FALSE(cache.detail("member-demo").isValid());
  EXPECT_FALSE(cache.hasDetail("member-demo"));

  ProblemDetail paid = makeDetail("member-demo");
  paid.paidOnly = true;
  EXPECT_FALSE(cache.putDetail(paid));
  ASSERT_TRUE(cache.setPaidOnly("pair-sum"));
  EXPECT_TRUE(cache.isPaidOnly("pair-sum"));
  ASSERT_TRUE(cache.setPaidOnly("pair-sum", false));
  EXPECT_FALSE(cache.isPaidOnly("pair-sum"));
}

TEST(ProblemCacheTest, ProblemCountAndHasAnyStatus) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("cache_test.db")));

  ProblemCache cache(&store);
  EXPECT_EQ(cache.problemCount(), 0);
  EXPECT_FALSE(cache.hasAnyStatus());

  Problem a = makeProblem("1", "two-sum");
  a.status = QStringLiteral("AC");
  ASSERT_TRUE(cache.putList({a, makeProblem("2", "b")}));
  EXPECT_EQ(cache.problemCount(), 2);
  EXPECT_TRUE(cache.hasAnyStatus());
  EXPECT_TRUE(cache.titleSlugs().contains(QStringLiteral("two-sum")));
  EXPECT_TRUE(cache.titleSlugs().contains(QStringLiteral("b")));

  // 清空状态后 hasAnyStatus 变 false（模拟匿名刷新全空后的判定）
  cache.updateStatuses({{QStringLiteral("1"), QString()}, {QStringLiteral("2"), QString()}});
  EXPECT_FALSE(cache.hasAnyStatus());
  EXPECT_EQ(cache.problemCount(), 2);  // 行数不变
}
