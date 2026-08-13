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

  // 人为把列表刷新时间改成 25 小时前 → 过期。
  ASSERT_TRUE(
      store.exec("UPDATE settings SET value='2020-01-01T00:00:00.000Z' "
                 "WHERE key='problem_list_fetched_at'"));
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
  ASSERT_TRUE(store.exec(
      QStringLiteral("UPDATE problem_cache SET examples_json='[\"nums = 9\"]'"
                     " WHERE title_slug='two-sum'")));
  EXPECT_FALSE(cache.isDetailFresh("two-sum"));

  // v2 格式（对象数组）即使输出为空也视为已迁移，避免每次打开都刷新
  ASSERT_TRUE(store.exec(
      QStringLiteral("UPDATE problem_cache SET examples_json='[{\"input\":\"nums = 9\","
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
