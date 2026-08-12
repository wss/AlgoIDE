#include "providers/leetcode/leetcode_dto.h"

#include <QJsonArray>

namespace alg::lc {

namespace {

QString safeString(const QJsonObject& o, const char* key) {
  return o.value(QLatin1String(key)).toString();
}

int safeInt(const QJsonObject& o, const char* key) {
  return o.value(QLatin1String(key)).toInt();
}

QVector<ProblemTag> parseTags(const QJsonArray& arr) {
  QVector<ProblemTag> tags;
  tags.reserve(arr.size());
  for (const auto& v : arr) {
    const QJsonObject o = v.toObject();
    ProblemTag t;
    t.slug = safeString(o, "slug");
    t.name = safeString(o, "name");
    t.translatedName = safeString(o, "translatedName");
    tags.push_back(std::move(t));
  }
  return tags;
}

}  // namespace

QJsonObject graphqlData(const QJsonObject& root) {
  return root.value("data").toObject();
}

ProblemListPage parseProblemList(const QJsonObject& data) {
  ProblemListPage page;
  const QJsonObject list = data.value("problemsetQuestionList").toObject();
  // 联调回填（2026-08-12 leetcode.cn）：真实 schema 为 total / frontendQuestionId；
  // 保留 totalNum / questionFrontendId 兜底兼容旧基线。
  page.totalNum = list.value("total").toInt(list.value("totalNum").toInt());
  const QJsonArray questions = list.value("questions").toArray();
  page.problems.reserve(questions.size());
  for (const auto& v : questions) {
    const QJsonObject o = v.toObject();
    Problem p;
    p.frontendId = safeString(o, "frontendQuestionId");
    if (p.frontendId.isEmpty()) p.frontendId = safeString(o, "questionFrontendId");
    p.title = safeString(o, "title");
    p.titleSlug = safeString(o, "titleSlug");
    p.difficulty = safeString(o, "difficulty").toLower();
    p.tags = parseTags(o.value("topicTags").toArray());
    page.problems.push_back(std::move(p));
  }
  return page;
}

ProblemDetail parseQuestionDetail(const QJsonObject& data) {
  const QJsonObject q = data.value("question").toObject();
  ProblemDetail d;
  d.questionId = safeString(q, "questionId");
  d.frontendId = safeString(q, "questionFrontendId");
  d.title = safeString(q, "title");
  d.titleSlug = safeString(q, "titleSlug");
  d.translatedTitle = safeString(q, "translatedTitle");
  d.difficulty = safeString(q, "difficulty").toLower();
  d.content = safeString(q, "content");
  d.translatedContent = safeString(q, "translatedContent");
  d.sampleTestCase = safeString(q, "sampleTestCase");
  d.metaData = safeString(q, "metaData");
  d.tags = parseTags(q.value("topicTags").toArray());

  const QJsonArray snippets = q.value("codeSnippets").toArray();
  d.codeSnippets.reserve(snippets.size());
  for (const auto& v : snippets) {
    const QJsonObject so = v.toObject();
    CodeSnippet s;
    s.lang = safeString(so, "lang");
    s.langSlug = safeString(so, "langSlug");
    s.code = safeString(so, "code");
    d.codeSnippets.push_back(std::move(s));
  }
  return d;
}

UserStatusDto parseUserStatus(const QJsonObject& data) {
  const QJsonObject u = data.value("userStatus").toObject();
  UserStatusDto d;
  d.isSignedIn = u.value("isSignedIn").toBool(false);
  d.username = safeString(u, "username");
  return d;
}

SubmitResponse parseSubmitResponse(const QJsonObject& obj) {
  SubmitResponse r;
  r.submissionId = safeString(obj, "submission_id");
  r.ok = !r.submissionId.isEmpty();
  return r;
}

JudgeResult parseJudgeResult(const QJsonObject& obj) {
  JudgeResult r;
  r.state = safeString(obj, "state");
  r.statusMsg = safeString(obj, "status_msg");
  r.statusCode = safeInt(obj, "status_code");
  r.totalCorrect = safeInt(obj, "total_correct");
  r.totalTestcases = safeInt(obj, "total_testcases");
  r.statusRuntime = safeString(obj, "status_runtime");
  r.memory = safeString(obj, "memory");
  r.codeOutput = safeString(obj, "code_output");
  r.codeAnswer = safeString(obj, "code_answer");
  r.runtimeError = safeString(obj, "runtime_error");
  r.compileError = safeString(obj, "compile_error");
  r.done = (r.state == "SUCCESS");
  return r;
}

}  // namespace alg::lc
