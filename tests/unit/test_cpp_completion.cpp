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
  EXPECT_EQ(ctx.objectName, QStringLiteral("node"));
  EXPECT_TRUE(ctx.memberAccess);
  EXPECT_TRUE(ctx.pointerAccess);
}

TEST(CppCompletionEngine, AnalyzesDotMemberAccess) {
  const auto ctx = CppCompletionEngine::analyzeContext(QStringLiteral("v.si"), 4);
  EXPECT_EQ(ctx.prefix, QStringLiteral("si"));
  EXPECT_EQ(ctx.objectName, QStringLiteral("v"));
  EXPECT_TRUE(ctx.memberAccess);
  EXPECT_FALSE(ctx.pointerAccess);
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

TEST(CppCompletionEngine, CompletesOnlyListNodeMembersForKnownVariable) {
  const QString code = QStringLiteral("ListNode* node = head; TreeNode* tree; node->ne");
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(code, code.size());
  EXPECT_TRUE(contains(candidates, QStringLiteral("next")));
  EXPECT_FALSE(contains(candidates, QStringLiteral("neighbors")));
  EXPECT_FALSE(contains(candidates, QStringLiteral("left")));

  const QString code2 = QStringLiteral("ListNode* node = head; node->");
  const QVector<CompletionCandidate> allMembers =
      CppCompletionEngine::complete(code2, code2.size());
  ASSERT_EQ(allMembers.size(), 2);
  EXPECT_FALSE(contains(allMembers, QStringLiteral("size")));
  EXPECT_EQ(allMembers.first().detail, QStringLiteral("ListNode 成员"));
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

// ============================ 代码片段（M4 补全增强） ============================

TEST(CppCompletionEngine, ForiSnippetWithCursorOffset) {
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(QStringLiteral("fori"), 4);
  ASSERT_FALSE(candidates.isEmpty());
  const CompletionCandidate& c = candidates.first();
  EXPECT_EQ(c.kind, QStringLiteral("snippet"));
  EXPECT_EQ(c.display, QStringLiteral("fori"));
  EXPECT_TRUE(c.text.startsWith(QStringLiteral("for (int i = 0; i < n; ++i) {")));
  EXPECT_FALSE(c.text.contains(QStringLiteral("$0")));  // 占位符已被移除
  EXPECT_GT(c.cursorOffset, 0);                         // 光标落在循环体
}

TEST(CppCompletionEngine, LeetCodeStructSnippets) {
  const QVector<CompletionCandidate> lnode =
      CppCompletionEngine::complete(QStringLiteral("lnode"), 5);
  ASSERT_FALSE(lnode.isEmpty());
  EXPECT_EQ(lnode.first().kind, QStringLiteral("snippet"));
  EXPECT_TRUE(lnode.first().text.contains(QStringLiteral("struct ListNode")));
  EXPECT_TRUE(lnode.first().text.contains(QStringLiteral("next")));

  const QVector<CompletionCandidate> tnode =
      CppCompletionEngine::complete(QStringLiteral("tnode"), 5);
  ASSERT_FALSE(tnode.isEmpty());
  EXPECT_TRUE(tnode.first().text.contains(QStringLiteral("struct TreeNode")));
  EXPECT_TRUE(tnode.first().text.contains(QStringLiteral("left")));
  EXPECT_TRUE(tnode.first().text.contains(QStringLiteral("right")));
}

TEST(CppCompletionEngine, WhileSnippetReplacesPlainKeyword) {
  // 同 display 的代码片段优先于关键字（neovim 习惯）：输入 while 只留一个片段候选
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(QStringLiteral("while"), 5);
  int whileDisplayCount = 0;
  for (const CompletionCandidate& c : candidates)
    if (c.display == QStringLiteral("while")) ++whileDisplayCount;
  EXPECT_EQ(whileDisplayCount, 1);
  bool sawSnippet = false;
  for (const CompletionCandidate& c : candidates)
    if (c.display == QStringLiteral("while") && c.kind == QStringLiteral("snippet") &&
        c.text.contains(QStringLiteral("while (cond)")))
      sawSnippet = true;
  EXPECT_TRUE(sawSnippet);
}

TEST(CppCompletionEngine, IfKeywordAndIfsSnippetCoexist) {
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(QStringLiteral("if"), 2);
  EXPECT_TRUE(contains(candidates, QStringLiteral("if")));  // 关键字
  bool sawSnippet = false;
  for (const CompletionCandidate& c : candidates)
    if (c.display == QStringLiteral("ifs") && c.kind == QStringLiteral("snippet")) sawSnippet = true;
  EXPECT_TRUE(sawSnippet);
}

// ============================ 库函数 / 成员扩充 ============================

TEST(CppCompletionEngine, LibraryFunctionsWithHeaderDetail) {
  const QVector<CompletionCandidate> sqrtCandidates =
      CppCompletionEngine::complete(QStringLiteral("sqr"), 3);
  bool sawSqrt = false;
  for (const CompletionCandidate& c : sqrtCandidates)
    if (c.text == QStringLiteral("sqrt") && c.detail == QStringLiteral("<cmath>")) sawSqrt = true;
  EXPECT_TRUE(sawSqrt);

  const QVector<CompletionCandidate> memsetCandidates =
      CppCompletionEngine::complete(QStringLiteral("mems"), 4);
  bool sawMemset = false;
  for (const CompletionCandidate& c : memsetCandidates)
    if (c.text == QStringLiteral("memset") && c.detail == QStringLiteral("<cstring>"))
      sawMemset = true;
  EXPECT_TRUE(sawMemset);
}

TEST(CppCompletionEngine, ExpandedStdMembers) {
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(QStringLiteral("std::nex"), 8);
  EXPECT_TRUE(contains(candidates, QStringLiteral("next_permutation")));

  const QVector<CompletionCandidate> clamp =
      CppCompletionEngine::complete(QStringLiteral("std::cl"), 7);
  EXPECT_TRUE(contains(clamp, QStringLiteral("clamp")));

  const QVector<CompletionCandidate> stoi =
      CppCompletionEngine::complete(QStringLiteral("std::sto"), 8);
  EXPECT_TRUE(contains(stoi, QStringLiteral("stoi")));
  EXPECT_TRUE(contains(stoi, QStringLiteral("stoll")));
}

TEST(CppCompletionEngine, ExpandedContainerMembers) {
  const QString code = QStringLiteral("string s; s.sta");
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(code, code.size());
  EXPECT_TRUE(contains(candidates, QStringLiteral("starts_with")));
  EXPECT_TRUE(contains(candidates, QStringLiteral("starts_with")));

  const QString code2 = QStringLiteral("map<int, int> counts; counts.con");
  const QVector<CompletionCandidate> candidates2 =
      CppCompletionEngine::complete(code2, code2.size());
  EXPECT_TRUE(contains(candidates2, QStringLiteral("contains")));
}

TEST(CppCompletionEngine, InfersTreeNodeAndStlDeclarations) {
  const QString treeCode = QStringLiteral("TreeNode* root = nullptr; root->");
  const QVector<CompletionCandidate> tree =
      CppCompletionEngine::complete(treeCode, treeCode.size());
  ASSERT_EQ(tree.size(), 3);
  EXPECT_TRUE(contains(tree, QStringLiteral("left")));
  EXPECT_TRUE(contains(tree, QStringLiteral("right")));
  EXPECT_TRUE(contains(tree, QStringLiteral("val")));
  EXPECT_FALSE(contains(tree, QStringLiteral("next")));

  const QString vectorCode = QStringLiteral("std::vector<int> nums; nums.");
  const QVector<CompletionCandidate> vector =
      CppCompletionEngine::complete(vectorCode, vectorCode.size());
  EXPECT_TRUE(contains(vector, QStringLiteral("push_back")));
  EXPECT_TRUE(contains(vector, QStringLiteral("emplace_back")));
  EXPECT_FALSE(contains(vector, QStringLiteral("c_str")));
  EXPECT_FALSE(contains(vector, QStringLiteral("left")));

  const QString stringCode = QStringLiteral("const std::string& text = input; text.");
  const QVector<CompletionCandidate> string =
      CppCompletionEngine::complete(stringCode, stringCode.size());
  EXPECT_TRUE(contains(string, QStringLiteral("substr")));
  EXPECT_TRUE(contains(string, QStringLiteral("c_str")));
  EXPECT_FALSE(contains(string, QStringLiteral("push_front")));
}

TEST(CppCompletionEngine, FallsBackToGenericMembersForUnknownType) {
  const QString code = QStringLiteral("ListNode* root; auto current = root; current->");
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(code, code.size());
  EXPECT_TRUE(contains(candidates, QStringLiteral("next")));
  EXPECT_TRUE(contains(candidates, QStringLiteral("size")));
}

TEST(CppCompletionEngine, HandlesWhitespaceAroundMemberAccess) {
  const QString code = QStringLiteral("TreeNode *root = nullptr; root -> ri");
  const auto context = CppCompletionEngine::analyzeContext(code, code.size());
  EXPECT_EQ(context.objectName, QStringLiteral("root"));
  EXPECT_TRUE(context.pointerAccess);
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(code, code.size());
  EXPECT_TRUE(contains(candidates, QStringLiteral("right")));
  EXPECT_FALSE(contains(candidates, QStringLiteral("left")));
}

// ============================ 上下文抑制 / 模糊匹配 ============================

TEST(CppCompletionEngine, SuppressedInsideLineComment) {
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(QStringLiteral("// ret"), 6);
  EXPECT_TRUE(candidates.isEmpty());
}

TEST(CppCompletionEngine, SuppressedInsideBlockComment) {
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(QStringLiteral("/* ret */ int x;"), 6);
  EXPECT_TRUE(candidates.isEmpty());
}

TEST(CppCompletionEngine, SuppressedInsideStringLiteral) {
  const QString text = QStringLiteral("string s = \"ret\";");
  // 光标位于字符串字面量 "ret" 内部（indexOf("ret")+2 = 'e' 之后）
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(text, text.indexOf(QStringLiteral("ret")) + 2);
  EXPECT_TRUE(candidates.isEmpty());
}

TEST(CppCompletionEngine, NotSuppressedInCode) {
  const QString text = QStringLiteral("int x; // 注释\nret");
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(text, text.size());
  EXPECT_FALSE(candidates.isEmpty());
  EXPECT_TRUE(contains(candidates, QStringLiteral("return")));
}

TEST(CppCompletionEngine, FuzzyMatchAppendsWhenNoExactHit) {
  // "lob" 无精确前缀候选 → 子序列匹配 lower_bound 兜底
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(QStringLiteral("lob"), 3);
  bool sawFuzzy = false;
  for (const CompletionCandidate& c : candidates)
    if (c.text == QStringLiteral("lower_bound") && c.detail.contains(QStringLiteral("模糊")))
      sawFuzzy = true;
  EXPECT_TRUE(sawFuzzy);
}

TEST(CppCompletionEngine, FuzzyNotTriggeredForShortPrefix) {
  // 前缀 <3 字符不启用模糊：'so' 精确前缀已有 sort 等，不应混入子序列候选
  const QVector<CompletionCandidate> candidates =
      CppCompletionEngine::complete(QStringLiteral("so"), 2);
  for (const CompletionCandidate& c : candidates)
    EXPECT_FALSE(c.detail.contains(QStringLiteral("模糊")));
}
