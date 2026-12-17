#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

#include <gtest/gtest.h>

#include "providers/leetcode/leetcode_dto.h"

namespace {

// fixture 使用 CMake 注入的绝对源码路径，支持任意独立构建目录。
QJsonObject loadFixture(const QString& name) {
  const QStringList candidates = {
      QString::fromUtf8(ALGOIDE_SOURCE_DIR) + QStringLiteral("/tests/unit/fixtures/") + name,
  };
  for (const QString& path : candidates) {
    QFile f(path);
    if (!f.exists()) continue;
    if (!f.open(QIODevice::ReadOnly)) {
      ADD_FAILURE() << "无法打开 fixture: " << path.toStdString();
      return {};
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (pe.error != QJsonParseError::NoError) {
      ADD_FAILURE() << "fixture JSON 解析失败: " << path.toStdString() << ": "
                    << pe.errorString().toStdString();
      return {};
    }
    return doc.object();
  }
  ADD_FAILURE() << "fixture 不存在: " << name.toStdString();
  return {};
}

TEST(LeetCodeDtoTest, GraphqlErrorsExposeOnlyBoundedMessages) {
  const QJsonObject root{
      {"errors", QJsonArray{QJsonObject{{"message", "Cannot query field \"unknownField\""},
                                         {"extensions", QJsonObject{{"secret", "not-logged"}}}},
                            QJsonObject{{"message", "second"}}}},
      {"data", QJsonObject{{"privateContent", "not-logged"}}}};
  const QString message = alg::lc::graphqlErrorSummary(root);
  EXPECT_TRUE(message.contains("unknownField"));
  EXPECT_TRUE(message.contains("second"));
  EXPECT_FALSE(message.contains("not-logged"));
  EXPECT_TRUE(alg::lc::graphqlErrorSummary(QJsonObject{{"data", QJsonObject{}}}).isEmpty());
}

TEST(LeetCodeDtoTest, QuestionNodeUsesIsPaidOnly) {
  const QJsonObject question{
      {"questionId", "1"}, {"questionFrontendId", "1"}, {"title", "Two Sum"},
      {"titleSlug", "two-sum"}, {"isPaidOnly", true}};
  EXPECT_TRUE(alg::lc::parseQuestionDetail(QJsonObject{{"question", question}}).paidOnly);
  EXPECT_TRUE(alg::lc::parseQuestionSummary(QJsonObject{{"question", question}}).paidOnly);
}

TEST(LeetCodeDtoTest, ParsesProblemListFromFixture) {
  const QJsonObject root = loadFixture("problemset_list.json");
  const auto page = alg::lc::parseProblemList(alg::lc::graphqlData(root));

  EXPECT_EQ(page.totalNum, 3);
  EXPECT_TRUE(page.hasMore);  // 分页标志（F12）
  ASSERT_EQ(page.problems.size(), 3);

  const auto& first = page.problems.at(0);
  EXPECT_EQ(first.frontendId, "101");
  EXPECT_EQ(first.title, "Pair Sum");
  EXPECT_EQ(first.titleCn, QStringLiteral("数对求和"));
  EXPECT_EQ(first.titleSlug, "pair-sum");
  EXPECT_EQ(first.difficulty, "easy");
  ASSERT_EQ(first.tags.size(), 2);
  EXPECT_EQ(first.tags.at(0).slug, "array");
  EXPECT_EQ(first.tags.at(0).name, "Array");
  EXPECT_EQ(first.tags.at(0).translatedName, QStringLiteral("数组"));
  // 做题状态 / 会员专属字段（✅ 已做标记；null → 空串）
  EXPECT_EQ(first.status, QStringLiteral("AC"));
  EXPECT_FALSE(first.paidOnly);

  EXPECT_EQ(page.problems.at(1).difficulty, "medium");
  EXPECT_EQ(page.problems.at(1).status, QStringLiteral("NOT_STARTED"));
  EXPECT_EQ(page.problems.at(2).difficulty, "hard");
  EXPECT_TRUE(page.problems.at(2).status.isEmpty());  // null → 空串
  EXPECT_FALSE(page.problems.at(2).paidOnly);
}

TEST(LeetCodeDtoTest, ProblemListToleratesMissingTitleCn) {
  // com 站点无 titleCn：中文标题为空，displayTitle 回退英文
  QJsonObject root;
  root["data"] = QJsonObject{{"problemsetQuestionList",
                              QJsonObject{{"total", 1},
                                          {"questions",
                                           QJsonArray{QJsonObject{{"frontendQuestionId", "1"},
                                                                  {"title", "Two Sum"},
                                                                  {"titleSlug", "two-sum"},
                                                                  {"difficulty", "EASY"}}}}}}};
  const auto page = alg::lc::parseProblemList(alg::lc::graphqlData(root));
  ASSERT_EQ(page.problems.size(), 1);
  EXPECT_TRUE(page.problems.at(0).titleCn.isEmpty());
  EXPECT_EQ(page.problems.at(0).displayTitle(), QStringLiteral("Two Sum"));
}

TEST(LeetCodeDtoTest, ParsesQuestionDetailFromFixture) {
  const QJsonObject root = loadFixture("question_detail.json");
  const auto d = alg::lc::parseQuestionDetail(alg::lc::graphqlData(root));

  EXPECT_EQ(d.questionId, "101");
  EXPECT_EQ(d.frontendId, "101");
  EXPECT_EQ(d.title, "Pair Sum");
  EXPECT_EQ(d.titleSlug, "pair-sum");
  EXPECT_EQ(d.translatedTitle, "数对求和");
  EXPECT_EQ(d.difficulty, "easy");
  EXPECT_FALSE(d.paidOnly);
  EXPECT_TRUE(d.content.contains("list of integers"));
  EXPECT_TRUE(d.translatedContent.contains("整数数组"));
  EXPECT_EQ(d.sampleTestCase, "[4,9,13,20]\n22");
  EXPECT_TRUE(d.metaData.contains("\"pairSum\""));
  EXPECT_TRUE(d.isValid());

  // M3（AC-05）：示例输入来自 exampleTestcaseList，期望输出从 content <pre> 块解析
  ASSERT_EQ(d.examples.size(), 3);
  EXPECT_EQ(d.examples.at(0).input, "[4,9,13,20]\n22");
  EXPECT_EQ(d.examples.at(0).output, "[1,2]");
  EXPECT_EQ(d.examples.at(1).input, "[5,8,11]\n16");
  EXPECT_EQ(d.examples.at(1).output, "[0,2]");
  EXPECT_EQ(d.examples.at(2).input, "[1,4,6]\n10");
  EXPECT_EQ(d.examples.at(2).output, "[1,2]");

  ASSERT_EQ(d.codeSnippets.size(), 2);
  EXPECT_EQ(d.codeSnippets.at(0).lang, "C++");
  EXPECT_EQ(d.codeSnippets.at(0).langSlug, "cpp");
  EXPECT_TRUE(d.codeSnippets.at(0).code.contains("class Solution"));

  ASSERT_EQ(d.tags.size(), 2);
  EXPECT_EQ(d.tags.at(0).translatedName, "数组");
}

TEST(LeetCodeDtoTest, ParsesPaidOnlyDetailMarker) {
  const QJsonObject question{
      {"questionId", "9001"}, {"questionFrontendId", "9001"},
      {"title", "Member Demo"}, {"titleSlug", "member-demo"}, {"paidOnly", true},
      {"content", "<p>not distributed</p>"}};
  const auto detail = alg::lc::parseQuestionDetail(
      alg::lc::graphqlData(QJsonObject{{"data", QJsonObject{{"question", question}}}}));
  EXPECT_TRUE(detail.paidOnly);
  EXPECT_TRUE(detail.isValid());
}

TEST(LeetCodeDtoTest, ParsesMultilineExampleOutput) {
  // 示例输出跨多行：收集 "Output:" 后至下一个大写标签行（Explanation:）为止，多行以换行连接。
  const QString content = QStringLiteral(
      "<pre>\n<strong>Input:</strong> grid = [[1,2],[3,4]]\n"
      "<strong>Output:</strong> [1,2,\n3,4]\n"
      "<strong>Explanation:</strong> just a demo.\n</pre>");
  QJsonObject question{
      {"questionId", "1"},
      {"questionFrontendId", "1"},
      {"title", "T"},
      {"titleSlug", "t"},
      {"content", content},
      {"sampleTestCase", QStringLiteral("grid = [[1,2],[3,4]]")},
      {"exampleTestcaseList", QJsonArray{QStringLiteral("grid = [[1,2],[3,4]]")}},
  };
  const QJsonObject root{{"data", QJsonObject{{"question", question}}}};
  const auto d = alg::lc::parseQuestionDetail(alg::lc::graphqlData(root));
  ASSERT_EQ(d.examples.size(), 1);
  EXPECT_EQ(d.examples.at(0).output, QStringLiteral("[1,2,\n3,4]"));
}

TEST(LeetCodeDtoTest, ParsesUserStatusFromFixture) {
  const QJsonObject root = loadFixture("user_status.json");
  const auto s = alg::lc::parseUserStatus(alg::lc::graphqlData(root));
  EXPECT_TRUE(s.isSignedIn);
  EXPECT_EQ(s.username, "algoide-test-user");
  EXPECT_EQ(s.displayName(), "algoide-test-user");  // 无 realName 时回退 username
}

TEST(LeetCodeDtoTest, UserStatusDisplayNamePrefersRealName) {
  QJsonObject root;
  root["data"] = QJsonObject{{"userStatus", QJsonObject{{"isSignedIn", true},
                                                        {"username", "login-id"},
                                                        {"realName", QStringLiteral("  张三  ")},
                                                        {"userSlug", "zhangsan"}}}};
  const auto s = alg::lc::parseUserStatus(alg::lc::graphqlData(root));
  EXPECT_EQ(s.username, "login-id");
  EXPECT_EQ(s.realName, QStringLiteral("  张三  "));
  EXPECT_EQ(s.userSlug, "zhangsan");
  EXPECT_EQ(s.displayName(), QStringLiteral("张三"));
}

TEST(LeetCodeDtoTest, ParsesUserPublicProfileCn) {
  QJsonObject root;
  root["data"] = QJsonObject{
      {"userProfilePublicProfile",
       QJsonObject{{"profile", QJsonObject{{"realName", QStringLiteral("在学C++的王某人")},
                                           {"userAvatar", "https://example.com/a.png"},
                                           {"userSlug", "re-shui-nuan-nan-wang-mou-ren"}}}}}};
  const auto p = alg::lc::parseUserPublicProfile(alg::lc::graphqlData(root));
  EXPECT_EQ(p.realName, QStringLiteral("在学C++的王某人"));
  EXPECT_EQ(p.avatar, "https://example.com/a.png");
  EXPECT_EQ(p.userSlug, "re-shui-nuan-nan-wang-mou-ren");
}

TEST(LeetCodeDtoTest, ParsesSubmitResponse) {
  const QJsonObject root = loadFixture("submit_result.json");
  const auto r = alg::lc::parseSubmitResponse(root);
  EXPECT_TRUE(r.ok);
  // 联调回填（2026-08-13）：leetcode.cn 真实返回数字 submission_id
  EXPECT_EQ(r.submissionId, "742108287");
}

TEST(LeetCodeDtoTest, ParsesSubmitResponseStringForm) {
  // 兼容基线假设的字符串形态（leetcode.com / 旧接口）
  const auto r = alg::lc::parseSubmitResponse(QJsonObject{{"submission_id", "590314708"}});
  EXPECT_TRUE(r.ok);
  EXPECT_EQ(r.submissionId, "590314708");
}

TEST(LeetCodeDtoTest, SubmitResponseToleratesMissingId) {
  const auto r = alg::lc::parseSubmitResponse(QJsonObject{{"error", "boom"}});
  EXPECT_FALSE(r.ok);
  EXPECT_TRUE(r.submissionId.isEmpty());
}

TEST(LeetCodeDtoTest, ParsesJudgeResultAccepted) {
  // fixture 为 2026-08-13 leetcode.cn 真实判题响应（numeric memory + status_memory）
  const QJsonObject root = loadFixture("check_result.json");
  const auto r = alg::lc::parseJudgeResult(root);
  EXPECT_TRUE(r.done);
  EXPECT_EQ(r.state, "SUCCESS");
  EXPECT_EQ(r.statusMsg, "Accepted");
  EXPECT_EQ(r.judgeStatus(), alg::JudgeStatus::Accepted);
  EXPECT_EQ(r.totalCorrect, 65);
  EXPECT_EQ(r.totalTestcases, 65);
  EXPECT_EQ(r.statusRuntime, "3 ms");
  EXPECT_EQ(r.memory, "14.8 MB");
}

TEST(LeetCodeDtoTest, ParsesJudgeResultStringMemoryFallback) {
  // 兼容基线假设的字符串 memory（leetcode.com / 旧响应）
  QJsonObject obj;
  obj["state"] = "SUCCESS";
  obj["status_code"] = 10;
  obj["memory"] = "6.2 MB";
  const auto r = alg::lc::parseJudgeResult(obj);
  EXPECT_TRUE(r.done);
  EXPECT_EQ(r.memory, "6.2 MB");
}

TEST(LeetCodeDtoTest, ParsesJudgeResultNumericMemoryWithoutStatusMemory) {
  // status_memory 缺失时按字节数换算 MB（回填：真实响应 memory=15108000 字节）
  QJsonObject obj;
  obj["state"] = "SUCCESS";
  obj["status_code"] = 10;
  obj["memory"] = 15108000;
  const auto r = alg::lc::parseJudgeResult(obj);
  EXPECT_EQ(r.memory, "14.4 MB");
}

TEST(LeetCodeDtoTest, ToleratesMissingFields) {
  // 容错：关键字段缺失时给默认值而不崩
  const QJsonObject root{{"data", QJsonObject()}};
  const auto page = alg::lc::parseProblemList(alg::lc::graphqlData(root));
  EXPECT_EQ(page.totalNum, 0);
  EXPECT_TRUE(page.problems.isEmpty());

  const auto detail = alg::lc::parseQuestionDetail(alg::lc::graphqlData(root));
  EXPECT_FALSE(detail.isValid());
  EXPECT_TRUE(detail.titleSlug.isEmpty());

  const auto r = alg::lc::parseJudgeResult(QJsonObject());
  EXPECT_FALSE(r.done);
  EXPECT_EQ(r.statusCode, 0);
}

TEST(LeetCodeDtoTest, ParsesStatusPageFromFixture) {
  // V1.9：/api/problems/all/ 状态快刷——ac→AC、notac→TRIED、null→空
  const QJsonDocument doc = QJsonDocument::fromJson(
      R"({"num_total":4,"stat_status_pairs":[
        {"stat":{"frontend_question_id":"1"},"status":"ac"},
        {"stat":{"frontend_question_id":"2"},"status":"notac"},
        {"stat":{"frontend_question_id":"3"},"status":null},
        {"stat":{"frontend_question_id":"LCP 82"},"status":null}
      ]})");
  const auto page = alg::lc::parseStatusPage(doc);
  EXPECT_TRUE(page.ok);
  EXPECT_EQ(page.totalNum, 4);
  ASSERT_EQ(page.items.size(), 4);
  EXPECT_EQ(page.items.at(0).status, QStringLiteral("AC"));
  EXPECT_EQ(page.items.at(1).status, QStringLiteral("TRIED"));
  EXPECT_TRUE(page.items.at(2).status.isEmpty());
  EXPECT_EQ(page.items.at(3).frontendId, QStringLiteral("LCP 82"));
}

TEST(LeetCodeDtoTest, ParsesStatusPageSlugTitleAndDifficultyFromFixture) {
  const QJsonObject root = loadFixture("status_list.json");
  const auto page = alg::lc::parseStatusPage(QJsonDocument(root));
  EXPECT_TRUE(page.ok);
  ASSERT_EQ(page.items.size(), 4);
  EXPECT_EQ(page.items.at(0).titleSlug, QStringLiteral("pair-sum"));
  EXPECT_EQ(page.items.at(0).difficulty, QStringLiteral("easy"));
  EXPECT_EQ(page.items.at(1).difficulty, QStringLiteral("medium"));
  EXPECT_EQ(page.items.at(3).frontendId, QStringLiteral("INTERVIEW 82"));
  EXPECT_EQ(page.items.at(3).titleSlug, QStringLiteral("interview-demo-82"));
  EXPECT_TRUE(page.items.at(3).paidOnly);
}

TEST(LeetCodeDtoTest, StatusPageSkipsHiddenQuestions) {
  const QJsonDocument doc = QJsonDocument::fromJson(
      R"({"num_total":2,"stat_status_pairs":[
        {"stat":{"frontend_question_id":"1","question__title_slug":"two-sum","question__hide":true},"status":null},
        {"stat":{"frontend_question_id":"2","question__title_slug":"add-two-numbers"},"status":"ac"}
      ]})");
  const auto page = alg::lc::parseStatusPage(doc);
  ASSERT_EQ(page.items.size(), 1);
  EXPECT_EQ(page.items.at(0).titleSlug, QStringLiteral("add-two-numbers"));
}

TEST(LeetCodeDtoTest, ParsesQuestionSummary) {
  QJsonObject root;
  root["data"] = QJsonObject{
      {"question", QJsonObject{{"questionFrontendId", "1"},
                               {"title", "Two Sum"},
                               {"titleSlug", "two-sum"},
                               {"translatedTitle", QStringLiteral("两数之和")},
                               {"difficulty", "EASY"},
                               {"paidOnly", false},
                               {"topicTags", QJsonArray{QJsonObject{{"slug", "array"},
                                                                    {"name", "Array"},
                                                                    {"translatedName",
                                                                     QStringLiteral("数组")}}}}}}};
  const auto p = alg::lc::parseQuestionSummary(alg::lc::graphqlData(root));
  EXPECT_EQ(p.frontendId, "1");
  EXPECT_EQ(p.titleSlug, "two-sum");
  EXPECT_EQ(p.titleCn, QStringLiteral("两数之和"));
  EXPECT_EQ(p.difficulty, "easy");
  ASSERT_EQ(p.tags.size(), 1);
  EXPECT_EQ(p.tags.at(0).translatedName, QStringLiteral("数组"));
}

TEST(LeetCodeDtoTest, StatusPageToleratesBrokenResponse) {
  EXPECT_FALSE(alg::lc::parseStatusPage(QJsonDocument()).ok);
  EXPECT_FALSE(alg::lc::parseStatusPage(QJsonDocument::fromJson("{}")).ok);
  EXPECT_FALSE(alg::lc::parseStatusPage(
                   QJsonDocument::fromJson(R"({"stat_status_pairs":"bad"})"))
                   .ok);
}

}  // namespace
