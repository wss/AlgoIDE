#include <QEventLoop>
#include <QFile>
#include <QFuture>
#include <QFutureWatcher>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

#include <QPromise>

#include <gtest/gtest.h>

#include "providers/leetcode/leetcode_api_spec.h"
#include "providers/leetcode/leetcode_provider.h"

namespace {

using alg::HttpResponse;
using alg::JudgeResult;
using alg::ProblemListPage;
using alg::ProblemQuery;
using alg::SubmitResponse;

// 读取 fixture 真实内容作为响应体
QByteArray fixtureBody(const QString& name) {
  const QStringList candidates = {
      QStringLiteral("tests/unit/fixtures/") + name,
      QStringLiteral("../tests/unit/fixtures/") + name,
  };
  for (const QString& path : candidates) {
    QFile f(path);
    if (f.open(QIODevice::ReadOnly)) return f.readAll();
  }
  return {};
}

// Fake 网络客户端：记录请求，按 fixture 返回。
struct FakeNetworkClient : alg::INetworkClient {
  QStringList urls;
  QList<QJsonDocument> bodies;
  QByteArray listResponsesBody;  // 为空时按 lc_{name} 规则匹配 fixture
  QByteArray detailResponsesBody;
  int forcedStatus = 0;  // 非 0 时强制返回该状态码（模拟 401/403）

  QFuture<HttpResponse> get(const QString& url, int timeoutMs) override {
    urls << url;
    // check 端点按 fixture 返回
    if (url.contains("/check/"))
      return completed({200, fixtureBody("check_result.json"), QString(), alg::err::Code::Ok});
    return completed({200, url.toUtf8(), QString(), alg::err::Code::Ok});
  }

  QFuture<HttpResponse> postJson(const QString& url, const QJsonDocument& body,
                                 int timeoutMs) override {
    urls << url;
    bodies << body;

    if (forcedStatus != 0)
      return completed({forcedStatus, QByteArray(), QString(), alg::err::Code::SessionExpired});

    QString fixture;
    if (url.contains("/graphql/")) {
      const QString op = body.object().value("operationName").toString();
      if (op == "problemsetQuestionList")
        fixture = "problemset_list.json";
      else if (op == "questionData")
        fixture = "question_detail.json";
      else if (op == "userStatus")
        fixture = "user_status.json";
    } else if (url.contains("/submit/")) {
      fixture = "submit_result.json";
    }
    const QByteArray payload = fixtureBody(fixture);
    return completed({200, payload, QString(), alg::err::Code::Ok});
  }

 private:
  static QFuture<HttpResponse> completed(const HttpResponse& r) {
    QPromise<HttpResponse> p;
    p.addResult(r);
    p.finish();
    return p.future();
  }
};

TEST(LeetCodeProviderTest, FetchProblemsSendsGraphqlAndParses) {
  FakeNetworkClient net;
  alg::lc::LeetCodeProvider provider(&net, alg::lc::Site::Cn);

  ProblemQuery q;
  q.offset = 0;
  q.limit = 10;

  QFutureWatcher<ProblemListPage> watcher;
  watcher.setFuture(provider.fetchProblems(q));
  QEventLoop loop;
  QObject::connect(&watcher, &QFutureWatcher<ProblemListPage>::finished, &loop, &QEventLoop::quit);
  loop.exec();

  const auto page = watcher.result();
  EXPECT_EQ(page.totalNum, 3488);
  ASSERT_EQ(page.problems.size(), 3);
  EXPECT_EQ(page.problems.at(0).titleSlug, "two-sum");

  ASSERT_EQ(net.urls.size(), 1);
  EXPECT_EQ(net.urls.at(0), QStringLiteral("https://leetcode.cn/graphql/"));
  const QJsonObject sent = net.bodies.at(0).object();
  EXPECT_EQ(sent.value("operationName").toString(), "problemsetQuestionList");
  EXPECT_EQ(sent.value("variables").toObject().value("limit").toInt(), 10);
}

TEST(LeetCodeProviderTest, FetchDetailSendsGraphqlAndParses) {
  FakeNetworkClient net;
  alg::lc::LeetCodeProvider provider(&net, alg::lc::Site::Cn);

  QFutureWatcher<alg::ProblemDetail> watcher;
  watcher.setFuture(provider.fetchProblemDetail("two-sum"));
  QEventLoop loop;
  QObject::connect(&watcher, &QFutureWatcher<alg::ProblemDetail>::finished, &loop,
                   &QEventLoop::quit);
  loop.exec();

  const auto detail = watcher.result();
  EXPECT_EQ(detail.questionId, "1");
  EXPECT_EQ(detail.titleSlug, "two-sum");
  EXPECT_TRUE(detail.metaData.contains("twoSum"));

  const QJsonObject sent = net.bodies.at(0).object();
  EXPECT_EQ(sent.value("operationName").toString(), "questionData");
  EXPECT_EQ(sent.value("variables").toObject().value("titleSlug").toString(), "two-sum");
}

TEST(LeetCodeProviderTest, SubmitAndPollUseContractEndpoints) {
  FakeNetworkClient net;
  alg::lc::LeetCodeProvider provider(&net, alg::lc::Site::Com);

  alg::Submission s;
  s.titleSlug = "two-sum";
  s.questionId = "1";
  s.code = "class Solution {};";

  // submit
  QFutureWatcher<SubmitResponse> sw;
  QEventLoop loop1;
  QObject::connect(&sw, &QFutureWatcher<SubmitResponse>::finished, &loop1, &QEventLoop::quit);
  sw.setFuture(provider.submit(s));
  loop1.exec();
  EXPECT_TRUE(sw.result().ok);
  EXPECT_EQ(sw.result().submissionId, "590314708");

  // poll（新的事件循环，避免复用已退出的 loop）
  QFutureWatcher<JudgeResult> jw;
  QEventLoop loop2;
  QObject::connect(&jw, &QFutureWatcher<JudgeResult>::finished, &loop2, &QEventLoop::quit);
  jw.setFuture(provider.pollSubmission("590314708"));
  loop2.exec();
  EXPECT_TRUE(jw.result().done);
  EXPECT_EQ(jw.result().statusMsg, "Accepted");

  EXPECT_TRUE(net.urls.at(0).contains("leetcode.com/problems/two-sum/submit/"));
  EXPECT_TRUE(net.urls.at(1).contains("leetcode.com/submissions/detail/590314708/check/"));
}

TEST(LeetCodeProviderTest, ValidateSessionParsesUserStatus) {
  FakeNetworkClient net;
  alg::lc::LeetCodeProvider provider(&net, alg::lc::Site::Cn);

  QFutureWatcher<alg::Session> watcher;
  QEventLoop loop;
  QObject::connect(&watcher, &QFutureWatcher<alg::Session>::finished, &loop, &QEventLoop::quit);
  watcher.setFuture(provider.validateSession());
  loop.exec();

  const auto session = watcher.result();
  EXPECT_TRUE(session.valid);
  EXPECT_EQ(session.username, "algoide-test-user");
  EXPECT_EQ(session.errorCode, static_cast<int>(alg::err::Code::Ok));
}

TEST(LeetCodeProviderTest, ValidateSessionMaps401ToExpired) {
  FakeNetworkClient net;
  net.forcedStatus = 401;
  alg::lc::LeetCodeProvider provider(&net, alg::lc::Site::Cn);

  QFutureWatcher<alg::Session> watcher;
  QEventLoop loop;
  QObject::connect(&watcher, &QFutureWatcher<alg::Session>::finished, &loop, &QEventLoop::quit);
  watcher.setFuture(provider.validateSession());
  loop.exec();

  const auto session = watcher.result();
  EXPECT_FALSE(session.valid);
  EXPECT_EQ(session.errorCode, static_cast<int>(alg::err::Code::SessionExpired));
}

}  // namespace
