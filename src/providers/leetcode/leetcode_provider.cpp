#include "providers/leetcode/leetcode_provider.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>

#include <QtConcurrent/QtConcurrent>

#include "infra/log_service.h"
#include "providers/leetcode/leetcode_dto.h"

namespace alg::lc {

namespace {

// GraphQL 查询体模板
QJsonDocument graphqlBody(const char* operationName, const char* query,
                          const QJsonObject& variables) {
  return QJsonDocument(QJsonObject{
      {"operationName", operationName},
      {"query", query},
      {"variables", variables},
  });
}

const char* kListQuery =
    "query problemsetQuestionList($categorySlug: String, $limit: Int, "
    "$skip: Int, $filters: QuestionListFilterInput) { "
    "problemsetQuestionList(categorySlug: $categorySlug, limit: $limit, "
    "skip: $skip, filters: $filters) { total questions { "
    "frontendQuestionId title titleSlug difficulty topicTags { slug name } } } }";

const char* kDetailQuery =
    "query questionData($titleSlug: String!) { question(titleSlug: $titleSlug) { "
    "questionId questionFrontendId title titleSlug translatedTitle difficulty "
    "content translatedContent sampleTestCase exampleTestcaseList metaData "
    "codeSnippets { lang langSlug code } topicTags { slug name translatedName } } }";

const char* kUserStatusQuery = "query userStatus { userStatus { isSignedIn username } }";

// 从 GraphQL 响应取 data 并解析（失败返回空对象）
QJsonObject parseData(const HttpResponse& r) {
  if (r.errorCode != err::Code::Ok) {
    LOG_WARN("lc request failed: {} (http {})", r.error.toStdString(), r.httpStatus);
    return {};
  }
  QJsonParseError pe;
  const QJsonDocument doc = QJsonDocument::fromJson(r.body, &pe);
  if (pe.error != QJsonParseError::NoError) {
    LOG_WARN("lc response invalid json: {}", pe.errorString().toStdString());
    return {};
  }
  return doc.object().value("data").toObject();
}

}  // namespace

LeetCodeProvider::LeetCodeProvider(INetworkClient* client, Site site)
    : client_(client), site_(site) {}

QFuture<ProblemListPage> LeetCodeProvider::fetchProblems(const ProblemQuery& q) {
  const QJsonObject variables{
      {"categorySlug", QString()},
      {"skip", q.offset},
      {"limit", q.limit},
      {"filters", QJsonObject()},
  };
  auto body = graphqlBody(kOpProblemList, kListQuery, variables);
  auto future = client_->postJson(graphqlEndpoint(site_), body);
  return future.then([](const HttpResponse& r) { return parseProblemList(parseData(r)); });
}

QFuture<ProblemDetail> LeetCodeProvider::fetchProblemDetail(const QString& titleSlug) {
  auto body = graphqlBody(kOpQuestionData, kDetailQuery, QJsonObject{{"titleSlug", titleSlug}});
  auto future = client_->postJson(graphqlEndpoint(site_), body);
  return future.then([](const HttpResponse& r) { return parseQuestionDetail(parseData(r)); });
}

QFuture<SubmitResponse> LeetCodeProvider::submit(const Submission& s) {
  const QJsonObject body{
      {"lang", "cpp"},
      {"question_id", s.questionId},
      {"typed_code", s.code},
  };
  auto future = client_->postJson(submitEndpoint(site_, s.titleSlug), QJsonDocument(body));
  return future.then([](const HttpResponse& r) {
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(r.body, &pe);
    if (pe.error != QJsonParseError::NoError) return SubmitResponse{};
    return parseSubmitResponse(doc.object());
  });
}

QFuture<JudgeResult> LeetCodeProvider::pollSubmission(const QString& submissionId) {
  auto future = client_->get(checkEndpoint(site_, submissionId));
  return future.then([](const HttpResponse& r) {
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(r.body, &pe);
    if (pe.error != QJsonParseError::NoError) return JudgeResult{};
    return parseJudgeResult(doc.object());
  });
}

QFuture<Session> LeetCodeProvider::validateSession() {
  auto body = graphqlBody(kOpUserStatus, kUserStatusQuery, {});
  auto future = client_->postJson(graphqlEndpoint(site_), body);
  return future.then([](const HttpResponse& r) {
    const UserStatusDto dto = parseUserStatus(parseData(r));
    Session s;
    s.username = dto.username;
    s.rawCookie = {};  // Cookie 由 SessionManager 持有
    s.valid = dto.isSignedIn;
    s.errorCode = static_cast<int>(r.errorCode);
    return s;
  });
}

}  // namespace alg::lc
