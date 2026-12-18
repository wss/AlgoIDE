#include <QComboBox>
#include <QPushButton>
#include <QSignalSpy>

#include <gtest/gtest.h>

#include "ui/problem_detail_model.h"
#include "ui/problem_detail_panel.h"
#include "ui/problem_filter_model.h"
#include "ui/problem_list_bridge.h"
#include "ui/problem_list_model.h"
#include "ui/problems_panel.h"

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
  EXPECT_EQ(m.data(idx, ProblemListModel::TranslatedTitleRole).toString(),
            QStringLiteral("Two Sum"));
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

TEST(ProblemFilterModelTest, KeywordMatchesIdEnglishTitleAndSlug) {
  ProblemListModel source;
  fillModel(&source);
  ProblemFilterModel proxy;
  proxy.setSourceModel(&source);

  EXPECT_EQ(proxy.rowCount(), 3);  // 无过滤

  proxy.setKeyword("sum");
  EXPECT_EQ(proxy.rowCount(), 1);  // 英文标题 / slug

  proxy.setKeyword("MEDIAN-OF-TWO");
  EXPECT_EQ(proxy.rowCount(), 1);  // slug，大小写不敏感

  proxy.setKeyword("4");
  EXPECT_EQ(proxy.rowCount(), 1);  // Median（题号）

  proxy.setKeyword("1");
  EXPECT_EQ(proxy.rowCount(), 1);  // Two Sum（题号）

  proxy.setKeyword("not-exist");
  EXPECT_EQ(proxy.rowCount(), 0);
}

TEST(ProblemFilterModelTest, KeywordMatchesChineseTitle) {
  ProblemListModel source;
  fillModel(&source);
  ProblemFilterModel proxy;
  proxy.setSourceModel(&source);

  proxy.setKeyword(QStringLiteral("两数"));
  EXPECT_EQ(proxy.rowCount(), 2);

  proxy.setKeyword(QStringLiteral("中位数"));
  EXPECT_EQ(proxy.rowCount(), 1);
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

TEST(ProblemListModelTest, StatusOnlyRefreshKeepsModelMapping) {
  ProblemListModel m;
  Problem first = makeProblem("1", "Two Sum", "two-sum", "Easy", {"array"});
  Problem second = makeProblem("2", "Add Two Numbers", "add-two-numbers", "Medium", {});
  m.setProblems({first, second});
  QSignalSpy resetSpy(&m, &QAbstractItemModel::modelAboutToBeReset);
  QSignalSpy changedSpy(&m, &QAbstractItemModel::dataChanged);

  first.status = QStringLiteral("AC");
  m.setProblems({first, second});

  EXPECT_EQ(resetSpy.count(), 0);
  ASSERT_EQ(changedSpy.count(), 1);
  EXPECT_EQ(changedSpy.at(0).at(0).toModelIndex().row(), 0);
  EXPECT_EQ(changedSpy.at(0).at(1).toModelIndex().row(), 0);
  EXPECT_EQ(changedSpy.at(0).at(2).value<QVector<int>>(),
            QVector<int>{ProblemListModel::StatusRole});
  EXPECT_EQ(m.data(m.index(0, 0), ProblemListModel::StatusRole).toString(), QStringLiteral("AC"));
  EXPECT_EQ(m.data(m.index(1, 0), ProblemListModel::StatusRole).toString(), QString());

  m.setProblems({first, second});
  EXPECT_EQ(resetSpy.count(), 0);
  EXPECT_EQ(changedSpy.count(), 1);
}

TEST(ProblemListModelTest, ExposesPaidOnlyRole) {
  ProblemListModel m;
  Problem p = makeProblem("9001", "Member Demo", "member-demo", "Medium", {});
  p.paidOnly = true;
  m.setProblems({p});
  EXPECT_TRUE(m.data(m.index(0, 0), ProblemListModel::PaidOnlyRole).toBool());
  EXPECT_EQ(m.roleNames().value(ProblemListModel::PaidOnlyRole), QByteArray("paidOnly"));
  EXPECT_FALSE(m.data(QModelIndex(), ProblemListModel::PaidOnlyRole).isValid());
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

TEST(ProblemFilterModelTest, TagFilterMatchesSlugEnglishAndChineseNames) {
  ProblemListModel source;
  Problem p = makeProblem("1", "Pair Sum", "pair-sum", "Easy", {});
  p.tags = {{QStringLiteral("array"), QStringLiteral("Array"), QStringLiteral("数组")}};
  source.setProblems({p});
  ProblemFilterModel proxy;
  proxy.setSourceModel(&source);
  for (const QString& key :
       {QStringLiteral("array"), QStringLiteral("Array"), QStringLiteral("数组")}) {
    proxy.setTags({key});
    EXPECT_EQ(proxy.rowCount(), 1) << key.toStdString();
  }
  proxy.setTags({QStringLiteral("math")});
  EXPECT_EQ(proxy.rowCount(), 0);
}

TEST(ProblemListBridgeTest, ClearFiltersRestoresAllControls) {
  alg::ProblemListBridge bridge;
  bridge.setAvailableTags({QStringLiteral("全部标签"), QStringLiteral("数组")},
                          {QString(), QStringLiteral("array")});
  bridge.setKeyword(QStringLiteral("pair"));
  bridge.setDifficultyIndex(2);
  bridge.setTagIndex(1);
  QSignalSpy tagSpy(&bridge, &alg::ProblemListBridge::tagEdited);
  bridge.clearFilters();
  EXPECT_TRUE(bridge.keyword().isEmpty());
  EXPECT_EQ(bridge.difficultyIndex(), 0);
  EXPECT_EQ(bridge.tagIndex(), 0);
  ASSERT_EQ(tagSpy.count(), 1);
  EXPECT_TRUE(tagSpy.at(0).at(0).toString().isEmpty());
}

TEST(ProblemsPanelTest, TagSelectionSurvivesRefreshAndClearRestoresRows) {
  QVector<Problem> problems;
  for (int i = 0; i < 3; ++i) {
    Problem p = makeProblem(QString::number(i + 1), QStringLiteral("Problem %1").arg(i),
                            QStringLiteral("problem-%1").arg(i), "Easy", {});
    alg::ProblemTag tag;
    tag.slug = i == 2 ? QStringLiteral("string") : QStringLiteral("array");
    tag.name = i == 2 ? QStringLiteral("String") : QStringLiteral("Array");
    tag.translatedName = i == 2 ? QStringLiteral("字符串") : QStringLiteral("数组");
    p.tags = {tag};
    problems.push_back(p);
  }
  alg::ProblemsPanel panel;
  panel.setProblems(problems);
  auto* tags = panel.findChild<QComboBox*>(QStringLiteral("tagFilterCombo"));
  auto* clear = panel.findChild<QPushButton*>(QStringLiteral("clearProblemFiltersButton"));
  ASSERT_NE(tags, nullptr);
  ASSERT_NE(clear, nullptr);
  EXPECT_EQ(tags->count(), 3);
  const int arrayIndex = tags->findData(QStringLiteral("array"));
  ASSERT_GE(arrayIndex, 0);
  EXPECT_EQ(tags->itemText(arrayIndex), QStringLiteral("数组"));
  panel.setTagFilter(QStringLiteral("array"));
  EXPECT_EQ(panel.visibleCount(), 2);
  const int selected = tags->currentIndex();
  panel.setProblems(problems);
  EXPECT_EQ(tags->currentIndex(), selected);
  EXPECT_EQ(panel.visibleCount(), 2);
  clear->click();
  EXPECT_EQ(panel.visibleCount(), 3);
  EXPECT_EQ(tags->currentIndex(), 0);
}

TEST(ProblemDetailModelTest, ExposesLocalizedUniqueTags) {
  alg::ProblemDetailModel model;
  alg::ProblemDetail detail;
  detail.tags = {{QStringLiteral("array"), QStringLiteral("Array"), QStringLiteral("数组")},
                 {QStringLiteral("array-copy"), QString(), QStringLiteral("数组")},
                 {QStringLiteral("hash-table"), QStringLiteral("Hash Table"), QString()}};
  model.setDetail(detail);
  EXPECT_EQ(model.tags(), QStringList({QStringLiteral("数组"), QStringLiteral("Hash Table")}));
  model.clear();
  EXPECT_TRUE(model.tags().isEmpty());
}

TEST(ProblemDetailPanelTest, AcceptsOnlyHttpAndHttpsExternalLinks) {
  EXPECT_TRUE(alg::ProblemDetailPanel::isSafeExternalLink(QStringLiteral("https://example.com/a")));
  EXPECT_TRUE(alg::ProblemDetailPanel::isSafeExternalLink(QStringLiteral("http://example.com")));
  EXPECT_FALSE(alg::ProblemDetailPanel::isSafeExternalLink(QStringLiteral("javascript:alert(1)")));
  EXPECT_FALSE(alg::ProblemDetailPanel::isSafeExternalLink(QStringLiteral("file:///C:/a.txt")));
  EXPECT_FALSE(alg::ProblemDetailPanel::isSafeExternalLink(QStringLiteral("ftp://example.com/a")));
  EXPECT_FALSE(
      alg::ProblemDetailPanel::isSafeExternalLink(QStringLiteral("https:///missing-host")));
  EXPECT_FALSE(alg::ProblemDetailPanel::isSafeExternalLink(QStringLiteral("/relative")));
}

}  // namespace
