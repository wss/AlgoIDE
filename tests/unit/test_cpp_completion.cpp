#include <gtest/gtest.h>

#include <QString>

#include "plugins/builtin/cpp_completion_engine.h"

using alg::editor::CppCompletionEngine;
using alg::editor::CompletionCandidate;

namespace {

// 在 fullText 的 cursorPos 处查询补全，返回 text 集合
QStringList completeTexts(const QString& fullText, int cursorPos) {
  QStringList result;
  for (const CompletionCandidate& c : CppCompletionEngine::complete(fullText, cursorPos))
    result << c.text;
  return result;
}

bool contains(const QVector<CompletionCandidate>& candidates, const QString& text) {
  for (const CompletionCandidate& c : candidates)
    if (c.text == text) return true;
  return false;
}

}  // namespace

TEST(CppCompletionEngine, AnalyzesPlainPrefix) {
  const auto ctx = CppCompletionEngine::analyzeContext(QStringLiteral("int x = vec"), 11);
  EXPECT_EQ(ctx.prefix, QStringLiteral("vec"));
  EXPECT_TRUE(ctx.qualifier.isEmpty());
  EXPECT_FALSE(ctx.memberAccess);
}

TEST(CppCompletionEngine, AnalyzesStdQualifier) {
  const auto ctx = CppCompletionEngine::analyzeContext(QStringLiteral("std::so"), 7);
  EXPECT_EQ(ctx.prefix, QStringLiteral("so"));
  EXPECT_EQ(ctx.qualifier, QStringLiteral("std"));
  EXPECT_FALSE(ctx.memberAccess);
}

TEST(CppCompletionEngine, AnalyzesArrowMemberAccess) {
  const auto ctx = CppCompletionEngine::analyzeContext(QStringLiteral("node->ne"), 8);
  EXPECT_EQ(ctx.prefix, QStringLiteral("ne"));
  EXPECT_TRUE(ctx.memberAccess);
}

TEST(CppCompletionEngine, AnalyzesDotMemberAccess) {
  const auto ctx = CppCompletionEngine::analyzeContext(QStringLiteral("v.si"), 4);
  EXPECT_EQ(ctx.prefix, QStringLiteral("si"));
  EXPECT_TRUE(ctx.memberAccess);
}

TEST(CppCompletionEngine, CompletesKeywordsByPrefix) {
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(QStringLiteral("ret"), 3);
  ASSERT_FALSE(candidates.isEmpty());
  EXPECT_TRUE(contains(candidates, QStringLiteral("return")));
  // 精确前缀匹配的 return 应排在首位
  EXPECT_EQ(candidates.first().text, QStringLiteral("return"));
  EXPECT_EQ(candidates.first().kind, QStringLiteral("keyword"));
}

TEST(CppCompletionEngine, CompletesTypesByPrefix) {
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(QStringLiteral("vect"), 4);
  EXPECT_TRUE(contains(candidates, QStringLiteral("vector")));
}

TEST(CppCompletionEngine, CompletesStdMembers) {
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(QStringLiteral("std::ma"), 7);
  EXPECT_TRUE(contains(candidates, QStringLiteral("map")));
  EXPECT_TRUE(contains(candidates, QStringLiteral("make_pair")));
  EXPECT_TRUE(contains(candidates, QStringLiteral("max")));
}

TEST(CppCompletionEngine, CompletesArrowMembersForListNode) {
  // 前缀 "ne" → ListNode 成员 next
  const QString code = QStringLiteral("ListNode* node = head; node->ne");
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(code, code.size());
  EXPECT_TRUE(contains(candidates, QStringLiteral("next")));
  EXPECT_TRUE(contains(candidates, QStringLiteral("neighbors")));

  // 前缀 "si" → 容器成员 size（成员访问上下文）
  const QString code2 = QStringLiteral("ListNode* node = head; node->si");
  const QVector<CompletionCandidate> candidates2 =
      CppCompletionEngine::complete(code2, code2.size());
  EXPECT_TRUE(contains(candidates2, QStringLiteral("size")));
}

TEST(CppCompletionEngine, CompletesDotContainerMembers) {
  const QString code = QStringLiteral("vector<int> v; v.pu");
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(code, code.size());
  EXPECT_TRUE(contains(candidates, QStringLiteral("push_back")));
}

TEST(CppCompletionEngine, CollectsDocumentIdentifiers) {
  const QString code =
      QStringLiteral("int twoSum(vector<int>& nums, int target) {\n  return target;\n}");
  // 光标在 "tar" 后：文档中出现过 target → 应给出 variable 候选
  const QString text = code + QStringLiteral("\nint tar");
  const QVector<CompletionCandidate> candidates = CppCompletionEngine::complete(text, text.size());
  EXPECT_TRUE(contains(candidates, QStringLiteral("target")));

  // 前缀 "tw" → twoSum 且后跟 '(' 应识别为 function
  const QString text2 = code + QStringLiteral("\nint tw");
  const QVector<CompletionCandidate> candidates2 =
      CppCompletionEngine::complete(text2, text2.size());
  bool sawFunction = false;
  for (const CompletionCandidate& c : candidates2)
    if (c.text == QStringLiteral("twoSum") && c.kind == QStringLiteral("function"))
      sawFunction = true;
  EXPECT_TRUE(sawFunction);
}

TEST(CppCompletionEngine, EmptyPrefixReturnsCandidatesForManualTrigger) {
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(QStringLiteral("int x = 0;"), 6);
  EXPECT_FALSE(candidates.isEmpty());
  EXPECT_TRUE(contains(candidates, QStringLiteral("return")));
}

TEST(CppCompletionEngine, FilterAndSortDedupesByKindWeight) {
  QVector<CompletionCandidate> mixed;
  CompletionCandidate c1;
  c1.text = QStringLiteral("return");
  c1.display = c1.text;
  c1.kind = QStringLiteral("variable");
  CompletionCandidate c2;
  c2.text = QStringLiteral("return");
  c2.display = c2.text;
  c2.kind = QStringLiteral("keyword");
  CompletionCandidate c3;
  c3.text = QStringLiteral("result");
  c3.display = c3.text;
  c3.kind = QStringLiteral("variable");
  mixed << c1 << c2 << c3;

  const QVector<CompletionCandidate> result =
      CppCompletionEngine::filterAndSort(mixed, QStringLiteral("r"));
  ASSERT_EQ(result.size(), 2);
  EXPECT_EQ(result[0].text, QStringLiteral("return"));
  EXPECT_EQ(result[0].kind, QStringLiteral("keyword"));
  EXPECT_EQ(result[1].text, QStringLiteral("result"));
}

TEST(CppCompletionEngine, ExactCasePrefixBeatsCaseInsensitive) {
  QVector<CompletionCandidate> mixed;
  CompletionCandidate lower;
  lower.text = QStringLiteral("vector");
  lower.display = lower.text;
  lower.kind = QStringLiteral("type");
  CompletionCandidate upper;
  upper.text = QStringLiteral("Vector");
  upper.display = upper.text;
  upper.kind = QStringLiteral("variable");
  mixed << lower << upper;
  // 前缀 "v"：vector 精确大小写匹配 → 应排前
  const QVector<CompletionCandidate> result =
      CppCompletionEngine::filterAndSort(mixed, QStringLiteral("v"));
  ASSERT_EQ(result.size(), 2);
  EXPECT_EQ(result[0].text, QStringLiteral("vector"));
}
