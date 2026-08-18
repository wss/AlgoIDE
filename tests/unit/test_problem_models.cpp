#include <gtest/gtest.h>

#include "ui/problem_filter_model.h"
#include "ui/problem_list_model.h"

namespace {

using alg::Problem;
using alg::ProblemFilterModel;
using alg::ProblemListModel;

Problem makeProblem(const QString& id, const QString& title, const QString& slug,
                    const QString& difficulty, const QStringList& tags,
                    const QString& titleCn = QString()) {
  Problem p;
  p.frontendId = id;
  p.title = title;
  p.titleCn = titleCn;
  p.titleSlug = slug;
  p.difficulty = difficulty;
  for (const QString& t : tags) {
    alg::ProblemTag tag;
    tag.slug = t;
    tag.name = t;
    p.tags.push_back(tag);
  }
  return p;
}

// 填充三道测试题目（Two Sum / Add Two Numbers / Median of Two Sorted Arrays）
void fillModel(ProblemListModel* m) {
  m->setProblems({
      makeProblem("1", "Two Sum", "two-sum", "Easy", {"array", "hash-table"},
                  QStringLiteral("两数之和")),
      makeProblem("2", "Add Two Numbers", "add-two-numbers", "Medium", {"linked-list", "math"},
                  QStringLiteral("两数相加")),
      makeProblem("4", "Median of Two Sorted Arrays", "median-of-two-sorted-arrays", "Hard",
                  {"array", "binary-search"}, QStringLiteral("寻找两个正序数组的中位数")),
  });
}

TEST(ProblemListModelTest, RowCountMatchesProblems) {
  ProblemListModel m;
  fillModel(&m);
  EXPECT_EQ(m.rowCount(), 3);
  EXPECT_EQ(m.rowCount(QModelIndex()), 3);
}

TEST(ProblemListModelTest, ExposesRoles) {
  ProblemListModel m;
  fillModel(&m);
  const QModelIndex idx = m.index(0, 0);
  EXPECT_EQ(m.data(idx, ProblemListModel::FrontendIdRole).toString(), "1");
  EXPECT_EQ(m.data(idx, ProblemListModel::TitleRole).toString(), "Two Sum");
  // cn 有中文标题 → TranslatedTitleRole 展示中文（PRD 8.1 V1.4）
  EXPECT_EQ(m.data(idx, ProblemListModel::TranslatedTitleRole).toString(),
            QStringLiteral("两数之和"));
  EXPECT_EQ(m.data(idx, ProblemListModel::TitleSlugRole).toString(), "two-sum");
  EXPECT_EQ(m.data(idx, ProblemListModel::DifficultyRole).toString(), "easy");

  const auto tags = m.data(idx, ProblemListModel::TagsRole).toStringList();
  ASSERT_EQ(tags.size(), 2);
  EXPECT_EQ(tags.at(0), "array");

  EXPECT_FALSE(m.data(QModelIndex(), ProblemListModel::TitleRole).isValid());
  EXPECT_FALSE(m.data(m.index(99, 0), ProblemListModel::TitleRole).isValid());
}

TEST(ProblemListModelTest, TranslatedTitleFallsBackToEnglish) {
  ProblemListModel m;
  m.setProblems({makeProblem("1", "Two Sum", "two-sum", "Easy", {})});  // 无中文
  const QModelIndex idx = m.index(0, 0);
  EXPECT_EQ(m.data(idx, ProblemListModel::TranslatedTitleRole).toString(), QStringLiteral("Two Sum"));
}

TEST(ProblemListModelTest, ProblemAtAndTitleSlugAt) {
  ProblemListModel m;
  fillModel(&m);
  ASSERT_NE(m.problemAt(1), nullptr);
  EXPECT_EQ(m.problemAt(1)->titleSlug, "add-two-numbers");
  EXPECT_EQ(m.titleSlugAt(1), "add-two-numbers");
  EXPECT_EQ(m.titleSlugAt(99), QString());
  EXPECT_EQ(m.problemAt(-1), nullptr);
}

TEST(ProblemListModelTest, SetProblemsReplacesContent) {
  ProblemListModel m;
  m.setProblems({makeProblem("1", "A", "a", "Easy", {})});
  EXPECT_EQ(m.rowCount(), 1);
  m.setProblems({});
  EXPECT_EQ(m.rowCount(), 0);
}

TEST(ProblemFilterModelTest, KeywordMatchesFrontendIdOnly) {
  ProblemListModel source;
  fillModel(&source);
  ProblemFilterModel proxy;
  proxy.setSourceModel(&source);

  EXPECT_EQ(proxy.rowCount(), 3);  // 无过滤

  proxy.setKeyword("sum");
  EXPECT_EQ(proxy.rowCount(), 0);  // 标题不再参与搜索

  proxy.setKeyword("4");
  EXPECT_EQ(proxy.rowCount(), 1);  // Median（题号）

  proxy.setKeyword("1");
  EXPECT_EQ(proxy.rowCount(), 1);  // Two Sum（题号）

  proxy.setKeyword("not-exist");
  EXPECT_EQ(proxy.rowCount(), 0);
}

TEST(ProblemFilterModelTest, KeywordIgnoresChineseTitle) {
  ProblemListModel source;
  fillModel(&source);
  ProblemFilterModel proxy;
  proxy.setSourceModel(&source);

  proxy.setKeyword(QStringLiteral("两数"));
  EXPECT_EQ(proxy.rowCount(), 0);

  proxy.setKeyword(QStringLiteral("中位数"));
  EXPECT_EQ(proxy.rowCount(), 0);
}

TEST(ProblemFilterModelTest, FiltersByDifficulty) {
  ProblemListModel source;
  fillModel(&source);
  ProblemFilterModel proxy;
  proxy.setSourceModel(&source);

  proxy.setDifficulty("medium");
  EXPECT_EQ(proxy.rowCount(), 1);

  proxy.setDifficulty("Hard");  // 大小写不敏感
  EXPECT_EQ(proxy.rowCount(), 1);

  proxy.setDifficulty("");
  EXPECT_EQ(proxy.rowCount(), 3);
}

TEST(ProblemFilterModelTest, FiltersByTagsAllOrNothing) {
  ProblemListModel source;
  fillModel(&source);
  ProblemFilterModel proxy;
  proxy.setSourceModel(&source);

  proxy.setTags({"array"});
  EXPECT_EQ(proxy.rowCount(), 2);  // Two Sum + Median

  proxy.setTags({"array", "hash-table"});
  EXPECT_EQ(proxy.rowCount(), 1);

  proxy.setTags({"array", "math"});
  EXPECT_EQ(proxy.rowCount(), 0);  // 没有同时含两者的题

  proxy.setTags({});
  EXPECT_EQ(proxy.rowCount(), 3);
}

TEST(ProblemFilterModelTest, CombinesKeywordDifficultyAndTags) {
  ProblemListModel source;
  fillModel(&source);
  ProblemFilterModel proxy;
  proxy.setSourceModel(&source);

  proxy.setKeyword("1");
  proxy.setDifficulty("easy");
  proxy.setTags({"array"});
  EXPECT_EQ(proxy.rowCount(), 1);

  proxy.setTags({"hash-table"});
  EXPECT_EQ(proxy.rowCount(), 1);

  proxy.setDifficulty("medium");
  EXPECT_EQ(proxy.rowCount(), 0);
}

TEST(ProblemListModelTest, ExposesStatusRole) {
  ProblemListModel m;
  Problem p = makeProblem("1", "Two Sum", "two-sum", "Easy", {});
  p.status = "AC";  // ✅ 已做标记
  m.setProblems({p});
  const QModelIndex idx = m.index(0, 0);
  EXPECT_EQ(m.data(idx, ProblemListModel::StatusRole).toString(), QStringLiteral("AC"));
  EXPECT_FALSE(m.data(QModelIndex(), ProblemListModel::StatusRole).isValid());
}

TEST(ProblemFilterModelTest, PassesThroughStatusRole) {
  ProblemListModel source;
  Problem p = makeProblem("1", "Two Sum", "two-sum", "Easy", {});
  p.status = "AC";
  source.setProblems({p});
  ProblemFilterModel proxy;
  proxy.setSourceModel(&source);
  const QModelIndex idx = proxy.index(0, 0);
  EXPECT_EQ(proxy.data(idx, ProblemListModel::StatusRole).toString(), QStringLiteral("AC"));
}

}  // namespace
