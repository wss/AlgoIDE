#include <QEventLoop>
#include <QFile>
#include <QFuture>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

#include <QPromise>

#include <algorithm>
#include <functional>
#include <sstream>

#include <spdlog/sinks/ostream_sink.h>
#include <gtest/gtest.h>

#include "infra/log_service.h"

#include "providers/leetcode/leetcode_api_spec.h"
#include "providers/leetcode/leetcode_provider.h"

#include <QVector>

namespace {

using alg::HttpResponse;
using alg::JudgeResult;
using alg::ProblemListFetchResult;
using alg::ProblemListPage;
using alg::ProblemQuery;
using alg::SubmitResponse;

// 即使断言提前返回，也必须解绑捕获器，避免 logger 持有已销毁的 stream。
class ScopedOstreamLog final {
 public:
  explicit ScopedOstreamLog(std::ostream& output)
      : capture_(std::make_shared<spdlog::sinks::ostream_sink_mt>(output)) {
    LogService::logger()->sinks().push_back(capture_);
  }
  ~ScopedOstreamLog() {
    const auto logger = LogService::logger();
    logger->flush();
    auto& sinks = logger->sinks();
    sinks.erase(std::remove(sinks.begin(), sinks.end(), capture_), sinks.end());
  }
  ScopedOstreamLog(const ScopedOstreamLog&) = delete;
  ScopedOstreamLog& operator=(const ScopedOstreamLog&) = delete;

 private:
  std::shared_ptr<spdlog::sinks::ostream_sink_mt> capture_;
};

// 读取 fixture 真实内容作为响应体；路径不依赖 CTest 的工作目录。
QByteArray fixtureBody(const QString& name) {
  const QStringList candidates = {
      QString::fromUtf8(ALGOIDE_SOURCE_DIR) + QStringLiteral("/tests/unit/fixtures/") + name,
  };
  for (const QString& path : candidates) {
    QFile f(path);
    if (f.open(QIODevice::ReadOnly)) return f.readAll();
  }
  ADD_FAILURE() << "无法读取 fixture: "
                << candidates.constFirst().toStdString();
  return {};
}

// Fake 网络客户端：记录请求，按 fixture 返回。
struct FakeNetworkClient : alg::INetworkClient {
  QStringList urls;
  QList<QJsonDocument> bodies;
  QByteArray listResponsesBody;  // 为空时按 lc_{name} 规则匹配 fixture
  QByteArray detailResponsesBody;
  int forcedStatus = 0;  // 非 0 时强制返回该状态码（模拟 401/403）
  QString rejectedSummarySlug;
  // 自定义列表分页响应：入参 (skip, limit)，返回 problemsetQuestionList JSON
  std::function<QByteArray(int, int)> listPage;

  QFuture<HttpResponse> get(const QString& url, int timeoutMs) override {
    urls << url;
    // check 端点按 fixture 返回
    if (url.contains("/check/"))
      return completed({200, fixtureBody("check_result.json"), QString(), alg::err::Code::Ok});
    // V1.9：状态快刷 REST 端点
    if (url.contains("/api/problems/all/"))
      return completed({200, fixtureBody("status_list.json"), QString(), alg::err::Code::Ok});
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
      if (op == "problemsetQuestionList") {
        if (listPage) {
          const QJsonObject variables = body.object().value("variables").toObject();
          return completed(
              {200, listPage(variables.value("skip").toInt(), variables.value("limit").toInt()),
               QString(), alg::err::Code::Ok});
        }
        fixture = "problemset_list.json";
      } else if (op == "questionData") {
        fixture = "question_detail.json";
      } else if (op == "questionTitle") {
        if (body.object().value("variables").toObject().value("titleSlug").toString() ==
            rejectedSummarySlug) {
          const QByteArray error = QJsonDocument(QJsonObject{
              {"errors", QJsonArray{QJsonObject{{"message", "Cannot query field \"premiumContent\""}}}}})
              .toJson(QJsonDocument::Compact);
          return completed({400, error, QStringLiteral("Bad Request"), alg::err::Code::ServerError});
        }
        fixture = "question_detail.json";
      } else if (op == "userStatus") {
        fixture = "user_status.json";
      }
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
  EXPECT_EQ(page.totalNum, 3);
  ASSERT_EQ(page.problems.size(), 3);
  EXPECT_EQ(page.problems.at(0).titleSlug, "pair-sum");
  // 中文标题（PRD 8.1 V1.4：cn 列表 titleCn 字段）
  EXPECT_EQ(page.problems.at(0).titleCn, QStringLiteral("数对求和"));
  EXPECT_EQ(page.problems.at(1).titleCn, QStringLiteral("拼接数值"));
  // 中文标签（nameTranslated）
  ASSERT_FALSE(page.problems.at(0).tags.isEmpty());
  EXPECT_EQ(page.problems.at(0).tags.at(0).translatedName, QStringLiteral("数组"));
  // 做题状态 / 会员专属字段（✅ 已做标记）
  EXPECT_EQ(page.problems.at(0).status, QStringLiteral("AC"));
  EXPECT_FALSE(page.problems.at(0).paidOnly);
  EXPECT_EQ(page.problems.at(1).status, QStringLiteral("NOT_STARTED"));
  EXPECT_TRUE(page.problems.at(2).status.isEmpty());  // null → 空串

  ASSERT_EQ(net.urls.size(), 1);
  EXPECT_EQ(net.urls.at(0), QStringLiteral("https://leetcode.cn/graphql/"));
  const QJsonObject sent = net.bodies.at(0).object();
  EXPECT_EQ(sent.value("operationName").toString(), "problemsetQuestionList");
  EXPECT_EQ(sent.value("variables").toObject().value("limit").toInt(), 10);
}

TEST(LeetCodeProviderTest, FetchAllProblemsPagesUntilTotal) {
  FakeNetworkClient net;
  // 模拟 250 题：每页 100 题，题号 skip+j+1；skip>=250 的页返回空
  net.listPage = [](int skip, int limit) {
    Q_UNUSED(limit);
    QJsonArray questions;
    for (int j = 0; j < 100 && skip + j < 250; ++j) {
      questions.append(QJsonObject{
          {"frontendQuestionId", QString::number(skip + j + 1)},
          {"title", QStringLiteral("Problem %1").arg(skip + j + 1)},
          {"titleCn", QString()},
          {"titleSlug", QStringLiteral("problem-%1").arg(skip + j + 1)},
          {"difficulty", "EASY"},
          {"topicTags", QJsonArray()},
      });
    }
    return QJsonDocument(QJsonObject{
                             {"data",
                              QJsonObject{{"problemsetQuestionList",
                                           QJsonObject{{"total", 250}, {"questions", questions}}}}}})
        .toJson(QJsonDocument::Compact);
  };
  alg::lc::LeetCodeProvider provider(&net, alg::lc::Site::Cn);

  QFutureWatcher<ProblemListFetchResult> watcher;
  QEventLoop loop;
  QObject::connect(&watcher, &QFutureWatcher<ProblemListFetchResult>::finished, &loop,
                   &QEventLoop::quit);
  watcher.setFuture(provider.fetchAllProblems());
  loop.exec();

  const ProblemListFetchResult result = watcher.result();
  EXPECT_TRUE(result.complete);
  const QVector<alg::Problem> problems = result.problems;
  EXPECT_EQ(problems.size(), 250);
  // 首波并发 4 页（skip 0/100/200/300），300 页空但仍计数 total → 正好 4 次请求
  EXPECT_EQ(net.urls.size(), 4);
  // 结果按题号升序且无缺失
  EXPECT_EQ(problems.first().frontendId, QStringLiteral("1"));
  EXPECT_EQ(problems.last().frontendId, QStringLiteral("250"));
  for (int i = 0; i < problems.size(); ++i)
    EXPECT_EQ(problems.at(i).frontendId, QString::number(i + 1));
}

TEST(LeetCodeProviderTest, FetchAllProblemsStopsOnFirstWaveFailure) {
  FakeNetworkClient net;
  net.forcedStatus = 500;  // 全部失败 → 首波 total 未知 → 重试一次后仍失败则收尾
  alg::lc::LeetCodeProvider provider(&net, alg::lc::Site::Cn);

  QFutureWatcher<ProblemListFetchResult> watcher;
  QEventLoop loop;
  QObject::connect(&watcher, &QFutureWatcher<ProblemListFetchResult>::finished, &loop,
                   &QEventLoop::quit);
  watcher.setFuture(provider.fetchAllProblems());
  loop.exec();

  const ProblemListFetchResult result = watcher.result();
  EXPECT_TRUE(result.problems.isEmpty());
  EXPECT_FALSE(result.complete);
  // H2：首波 4 页全失败 → 对该波 4 个 offset 重试一次（仍失败）→ 收尾。
  EXPECT_EQ(net.urls.size(), 8);
}

TEST(LeetCodeProviderTest, FetchAllProblemsRetriesFailedPageOnce) {
  FakeNetworkClient net;
  int failedOnce = 0;  // 第 1 次请求 skip==100 时返回失败页，重试时成功
  net.listPage = [&failedOnce](int skip, int limit) {
    Q_UNUSED(limit);
    QJsonArray questions;
    for (int j = 0; j < 100 && skip + j < 250; ++j) {
      questions.append(QJsonObject{
          {"frontendQuestionId", QString::number(skip + j + 1)},
          {"title", QStringLiteral("Problem %1").arg(skip + j + 1)},
          {"titleSlug", QStringLiteral("problem-%1").arg(skip + j + 1)},
          {"difficulty", "EASY"},
          {"topicTags", QJsonArray()},
      });
    }
    if (skip == 100 && failedOnce == 0) {
      ++failedOnce;
      // 模拟该页失败（totalNum<=0，问题不并入结果）
      return QJsonDocument(QJsonObject{
                               {"data",
                                QJsonObject{{"problemsetQuestionList",
                                             QJsonObject{{"total", 0},
                                                         {"questions", QJsonArray()}}}}}})
          .toJson(QJsonDocument::Compact);
    }
    return QJsonDocument(QJsonObject{
                             {"data",
                              QJsonObject{{"problemsetQuestionList",
                                           QJsonObject{{"total", 250},
                                                       {"hasMore", false},
                                                       {"questions", questions}}}}}})
        .toJson(QJsonDocument::Compact);
  };
  alg::lc::LeetCodeProvider provider(&net, alg::lc::Site::Cn);

  QFutureWatcher<ProblemListFetchResult> watcher;
  QEventLoop loop;
  QObject::connect(&watcher, &QFutureWatcher<ProblemListFetchResult>::finished, &loop,
                   &QEventLoop::quit);
  watcher.setFuture(provider.fetchAllProblems());
  loop.exec();

  const ProblemListFetchResult result = watcher.result();
  EXPECT_TRUE(result.complete);
  EXPECT_EQ(result.problems.size(), 250);
  // 首波 4 页 + 失败页重试 1 页 = 5 次请求
  EXPECT_EQ(net.urls.size(), 5);
}

TEST(LeetCodeProviderTest, FetchAllProblemsReportsProgressPerWave) {
  FakeNetworkClient net;
  net.listPage = [](int skip, int limit) {
    Q_UNUSED(limit);
    QJsonArray questions;
    for (int j = 0; j < 100 && skip + j < 150; ++j) {
      questions.append(QJsonObject{
          {"frontendQuestionId", QString::number(skip + j + 1)},
          {"title", QStringLiteral("Problem %1").arg(skip + j + 1)},
          {"titleSlug", QStringLiteral("problem-%1").arg(skip + j + 1)},
          {"difficulty", "EASY"},
          {"topicTags", QJsonArray()},
      });
    }
    return QJsonDocument(QJsonObject{
                             {"data",
                              QJsonObject{{"problemsetQuestionList",
                                           QJsonObject{{"total", 150},
                                                       {"hasMore", false},
                                                       {"questions", questions}}}}}})
        .toJson(QJsonDocument::Compact);
  };
  alg::lc::LeetCodeProvider provider(&net, alg::lc::Site::Cn);
  QVector<int> fetchedLog;
  QVector<int> totalLog;
  provider.setListProgressCallback([&fetchedLog, &totalLog](int fetched, int total) {
    fetchedLog.append(fetched);
    totalLog.append(total);
  });

  QFutureWatcher<ProblemListFetchResult> watcher;
  QEventLoop loop;
  QObject::connect(&watcher, &QFutureWatcher<ProblemListFetchResult>::finished, &loop,
                   &QEventLoop::quit);
  watcher.setFuture(provider.fetchAllProblems());
  loop.exec();

  ASSERT_FALSE(fetchedLog.isEmpty());
  EXPECT_EQ(fetchedLog.last(), 150);
  EXPECT_EQ(totalLog.last(), 150);
}

TEST(LeetCodeProviderTest, FetchDetailSendsGraphqlAndParses) {
  FakeNetworkClient net;
  alg::lc::LeetCodeProvider provider(&net, alg::lc::Site::Cn);

  QFutureWatcher<alg::ProblemDetail> watcher;
  watcher.setFuture(provider.fetchProblemDetail("pair-sum"));
  QEventLoop loop;
  QObject::connect(&watcher, &QFutureWatcher<alg::ProblemDetail>::finished, &loop,
                   &QEventLoop::quit);
  loop.exec();

  const auto detail = watcher.result();
  EXPECT_EQ(detail.questionId, "101");
  EXPECT_EQ(detail.titleSlug, "pair-sum");
  EXPECT_FALSE(detail.paidOnly);
  EXPECT_TRUE(detail.metaData.contains("pairSum"));

  const QJsonObject sent = net.bodies.at(0).object();
  EXPECT_EQ(sent.value("operationName").toString(), "questionData");
  EXPECT_EQ(sent.value("variables").toObject().value("titleSlug").toString(), "pair-sum");
  EXPECT_TRUE(sent.value("query").toString().contains(QStringLiteral("isPaidOnly")));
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
  EXPECT_EQ(sw.result().submissionId, "742108287");

  // poll（新的事件循环，避免复用已退出的 loop）
  QFutureWatcher<JudgeResult> jw;
  QEventLoop loop2;
  QObject::connect(&jw, &QFutureWatcher<JudgeResult>::finished, &loop2, &QEventLoop::quit);
  jw.setFuture(provider.pollSubmission("742108287"));
  loop2.exec();
  EXPECT_TRUE(jw.result().done);
  EXPECT_EQ(jw.result().statusMsg, "Accepted");

  EXPECT_TRUE(net.urls.at(0).contains("leetcode.com/problems/two-sum/submit/"));
  EXPECT_TRUE(net.urls.at(1).contains("leetcode.com/submissions/detail/742108287/check/"));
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

TEST(LeetCodeProviderTest, FetchAllProblemStatusParsesRestEndpoint) {
  FakeNetworkClient net;
  alg::lc::LeetCodeProvider provider(&net, alg::lc::Site::Cn);

  QFutureWatcher<alg::ProblemStatusPage> watcher;
  QEventLoop loop;
  QObject::connect(&watcher, &QFutureWatcher<alg::ProblemStatusPage>::finished, &loop,
                   &QEventLoop::quit);
  watcher.setFuture(provider.fetchAllProblemStatus());
  loop.exec();

  // V1.9：单请求（成功不重试）→ /api/problems/all/
  ASSERT_EQ(net.urls.size(), 1);
  EXPECT_EQ(net.urls.at(0), QStringLiteral("https://leetcode.cn/api/problems/all/"));

  const auto page = watcher.result();
  EXPECT_TRUE(page.ok);
  EXPECT_EQ(page.totalNum, 4);
  ASSERT_EQ(page.items.size(), 4);
  EXPECT_EQ(page.items.at(0).frontendId, QStringLiteral("101"));
  EXPECT_EQ(page.items.at(0).titleSlug, QStringLiteral("pair-sum"));
  EXPECT_EQ(page.items.at(0).difficulty, QStringLiteral("easy"));
  EXPECT_EQ(page.items.at(0).status, QStringLiteral("AC"));    // "ac" → AC
  EXPECT_EQ(page.items.at(1).status, QStringLiteral("TRIED")); // "notac" → TRIED
  EXPECT_TRUE(page.items.at(2).status.isEmpty());              // null → 空
  EXPECT_EQ(page.items.at(3).frontendId, QStringLiteral("INTERVIEW 82"));
}

TEST(LeetCodeProviderTest, FetchProblemSummariesUsesQuestionTitle) {
  FakeNetworkClient net;
  alg::lc::LeetCodeProvider provider(&net, alg::lc::Site::Cn);

  QFutureWatcher<alg::ProblemSummaryResult> watcher;
  QEventLoop loop;
  QObject::connect(&watcher, &QFutureWatcher<alg::ProblemSummaryResult>::finished, &loop,
                   &QEventLoop::quit);
  watcher.setFuture(provider.fetchProblemSummaries({QStringLiteral("pair-sum")}));
  loop.exec();

  const auto result = watcher.result();
  ASSERT_EQ(result.problems.size(), 1);
  EXPECT_EQ(result.problems.at(0).titleSlug, QStringLiteral("pair-sum"));
  EXPECT_EQ(result.problems.at(0).titleCn, QStringLiteral("数对求和"));
  EXPECT_TRUE(result.attempted);
  EXPECT_TRUE(result.failedSlugs.isEmpty());
  ASSERT_FALSE(net.bodies.isEmpty());
  EXPECT_EQ(net.bodies.at(0).object().value("operationName").toString(),
            QStringLiteral("questionTitle"));
}

TEST(LeetCodeProviderTest, SummaryRejectionIsLocalAndDoesNotRetry) {
  FakeNetworkClient net;
  net.rejectedSummarySlug = QStringLiteral("member-demo");
  std::ostringstream logOutput;
  ScopedOstreamLog capture(logOutput);
  alg::lc::LeetCodeProvider provider(&net, alg::lc::Site::Cn);
  QFutureWatcher<alg::ProblemSummaryResult> watcher;
  QEventLoop loop;
  QObject::connect(&watcher, &QFutureWatcher<alg::ProblemSummaryResult>::finished, &loop,
                   &QEventLoop::quit);
  watcher.setFuture(provider.fetchProblemSummaries(
      {QStringLiteral("pair-sum"), QStringLiteral("member-demo")}));
  loop.exec();
  const auto result = watcher.result();
  ASSERT_EQ(result.problems.size(), 1);
  EXPECT_EQ(result.failedSlugs, QVector<QString>({QStringLiteral("member-demo")}));
  EXPECT_FALSE(result.retryableFailure);
  EXPECT_EQ(net.urls.size(), 2);  // HTTP 400 不是可重试的传输故障
  LogService::logger()->flush();
  EXPECT_TRUE(logOutput.str().find("op=questionTitle") != std::string::npos);
  EXPECT_TRUE(logOutput.str().find("context=member-demo") != std::string::npos);
  EXPECT_TRUE(logOutput.str().find("Cannot query field") != std::string::npos);
}

TEST(LeetCodeProviderTest, FetchProblemsFromStartsAtGivenSkip) {
  FakeNetworkClient net;
  net.listPage = [](int skip, int limit) {
    return QByteArrayLiteral(
        "{\"data\":{\"problemsetQuestionList\":{\"total\":302,\"hasMore\":false,"
        "\"questions\":[{\"frontendQuestionId\":\"301\",\"title\":\"p301\","
        "\"titleCn\":\"\",\"titleSlug\":\"p301\",\"difficulty\":\"EASY\","
        "\"paidOnly\":false,\"status\":null,\"topicTags\":[]}]}}}");
  };
  alg::lc::LeetCodeProvider provider(&net, alg::lc::Site::Cn);

  QFutureWatcher<alg::ProblemListFetchResult> watcher;
  QEventLoop loop;
  QObject::connect(&watcher, &QFutureWatcher<alg::ProblemListFetchResult>::finished, &loop,
                   &QEventLoop::quit);
  watcher.setFuture(provider.fetchProblemsFrom(300));
  loop.exec();

  const auto result = watcher.result();
  EXPECT_TRUE(result.complete);
  ASSERT_EQ(result.problems.size(), 1);
  EXPECT_EQ(result.problems.at(0).frontendId, QStringLiteral("301"));
}

}  // namespace
