#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

#include <gtest/gtest.h>

#include "providers/leetcode/leetcode_dto.h"

namespace {

// fixture 读取：tests/unit/fixtures/<name>（工作目录为 build 时用源码相对路径回退）
QJsonObject loadFixture(const QString& name) {
  const QStringList candidates = {
      QStringLiteral("tests/unit/fixtures/") + name,
      QStringLiteral("../tests/unit/fixtures/") + name,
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

TEST(LeetCodeDtoTest, ParsesProblemListFromFixture) {
  const QJsonObject root = loadFixture("problemset_list.json");
  const auto page = alg::lc::parseProblemList(alg::lc::graphqlData(root));

  EXPECT_EQ(page.totalNum, 4406);
  ASSERT_EQ(page.problems.size(), 3);

  const auto& first = page.problems.at(0);
  EXPECT_EQ(first.frontendId, "1");
  EXPECT_EQ(first.title, "Two Sum");
  EXPECT_EQ(first.titleSlug, "two-sum");
  EXPECT_EQ(first.difficulty, "easy");
  ASSERT_EQ(first.tags.size(), 2);
  EXPECT_EQ(first.tags.at(0).slug, "array");
  EXPECT_EQ(first.tags.at(0).name, "Array");

  EXPECT_EQ(page.problems.at(1).difficulty, "medium");
  EXPECT_EQ(page.problems.at(2).difficulty, "hard");
}

TEST(LeetCodeDtoTest, ParsesQuestionDetailFromFixture) {
  const QJsonObject root = loadFixture("question_detail.json");
  const auto d = alg::lc::parseQuestionDetail(alg::lc::graphqlData(root));

  EXPECT_EQ(d.questionId, "1");
  EXPECT_EQ(d.frontendId, "1");
  EXPECT_EQ(d.title, "Two Sum");
  EXPECT_EQ(d.titleSlug, "two-sum");
  EXPECT_EQ(d.translatedTitle, "两数之和");
  EXPECT_EQ(d.difficulty, "easy");
  EXPECT_TRUE(d.content.contains("array of integers"));
  EXPECT_TRUE(d.translatedContent.contains("整数数组"));
  EXPECT_EQ(d.sampleTestCase, "[2,7,11,15]\n9");
  EXPECT_TRUE(d.metaData.contains("\"twoSum\""));
  EXPECT_TRUE(d.isValid());

  // M3（AC-05）：示例输入来自 exampleTestcaseList，期望输出从 content <pre> 块解析
  ASSERT_EQ(d.examples.size(), 3);
  EXPECT_EQ(d.examples.at(0).input, "[2,7,11,15]\n9");
  EXPECT_EQ(d.examples.at(0).output, "[0,1]");
  EXPECT_EQ(d.examples.at(1).input, "[3,2,4]\n6");
  EXPECT_EQ(d.examples.at(1).output, "[1,2]");
  EXPECT_EQ(d.examples.at(2).input, "[3,3]\n6");
  EXPECT_EQ(d.examples.at(2).output, "[0,1]");

  ASSERT_EQ(d.codeSnippets.size(), 2);
  EXPECT_EQ(d.codeSnippets.at(0).lang, "C++");
  EXPECT_EQ(d.codeSnippets.at(0).langSlug, "cpp");
  EXPECT_TRUE(d.codeSnippets.at(0).code.contains("class Solution"));

  ASSERT_EQ(d.tags.size(), 2);
  EXPECT_EQ(d.tags.at(0).translatedName, "数组");
}

TEST(LeetCodeDtoTest, ParsesUserStatusFromFixture) {
  const QJsonObject root = loadFixture("user_status.json");
  const auto s = alg::lc::parseUserStatus(alg::lc::graphqlData(root));
  EXPECT_TRUE(s.isSignedIn);
  EXPECT_EQ(s.username, "algoide-test-user");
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

}  // namespace
