#include <QEventLoop>
#include <QFuture>
#include <QFutureWatcher>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <functional>

#include <gtest/gtest.h>

#include "core/problem_cache.h"
#include "core/problem_service.h"
#include "infra/sqlite_store.h"

namespace {

using alg::Problem;
using alg::ProblemDetail;
using alg::ProblemListPage;
using alg::ProblemQuery;

Problem makeProblem(const QString& id, const QString& slug) {
  Problem p;
  p.frontendId = id;
  p.title = slug;
  p.titleSlug = slug;
  p.difficulty = "Easy";
  return p;
}

ProblemDetail makeDetail(const QString& slug) {
  ProblemDetail d;
  d.questionId = "1";
  d.frontendId = "1";
  d.title = slug;
  d.titleSlug = slug;
  d.difficulty = "Easy";
  d.content = "<p>desc</p>";
  d.metaData = "{}";
  alg::CodeSnippet s;
  s.lang = "C++";
  s.langSlug = "cpp";
  s.code = "class Solution { public: };";
  d.codeSnippets = {s};
  return d;
}

// Fake Provider：可配置返回值，计数调用。
struct FakeProvider : alg::IProblemProvider {
  ProblemListPage listResult;
  ProblemDetail detailResult;
  bool validDetail = true;
  int listCalls = 0;
  int detailCalls = 0;

  // 覆盖 fetchAllProblems 返回不完整结果（H2 测试用）。
  bool useAllOverride = false;
  alg::ProblemListFetchResult allResult;
  std::function<void(int, int)> progressCb;

  // V1.9 快路径：状态快照与新题摘要
  alg::ProblemStatusPage statusPage;  // 默认 ok=false（不支持 → 上层走旧回退路径）
  int statusCalls = 0;
  int incrementalSkip = -1;
  alg::ProblemSummaryResult summaryResult;
  int summaryCalls = 0;
  QVector<QString> requestedSummarySlugs;

  QFuture<ProblemListPage> fetchProblems(const ProblemQuery& q) override {
    ++listCalls;
    return ready(listResult);
  }
  QFuture<ProblemDetail> fetchProblemDetail(const QString& titleSlug) override {
    ++detailCalls;
    if (!validDetail) return ready(ProblemDetail{});
    return ready(detailResult);
  }
  QFuture<alg::SubmitResponse> submit(const alg::Submission& s) override {
    return ready(alg::SubmitResponse{});
  }
  QFuture<alg::JudgeResult> pollSubmission(const QString& id) override {
    return ready(alg::JudgeResult{});
  }
  QFuture<alg::Session> validateSession() override { return ready(alg::Session{}); }

  void setListProgressCallback(std::function<void(int, int)> cb) override {
    progressCb = std::move(cb);
  }

  QFuture<alg::ProblemListFetchResult> fetchAllProblems() override {
    if (useAllOverride) {
      // 模拟 Provider 在完成时回调进度（M8 信号链路）
      if (progressCb)
        progressCb(static_cast<int>(allResult.problems.size()),
                   allResult.complete ? static_cast<int>(allResult.problems.size()) : -1);
      return ready(allResult);
    }
    return alg::IProblemProvider::fetchAllProblems();  // 默认退化单页
  }

  QFuture<alg::ProblemListFetchResult> fetchProblemsFrom(int skip) override {
    ++listCalls;
    incrementalSkip = skip;
    return ready(allResult);
  }

  QFuture<alg::ProblemStatusPage> fetchAllProblemStatus() override {
    ++statusCalls;
    return ready(statusPage);
  }

  QFuture<alg::ProblemSummaryResult> fetchProblemSummaries(const QVector<QString>& slugs) override {
    ++summaryCalls;
    requestedSummarySlugs = slugs;
    return ready(summaryResult);
  }

 private:
  template <typename T>
  static QFuture<T> ready(const T& v) {
    QPromise<T> p;
    p.addResult(v);
    p.finish();
    return p.future();
  }
};

TEST(ProblemServiceTest, RefreshListEmitsListReady) {
  FakeProvider provider;
  provider.listResult.totalNum = 5;
  provider.listResult.problems = {makeProblem("1", "two-sum")};

  alg::ProblemService service(&provider);
  QSignalSpy spy(&service, &alg::ProblemService::listReady);
  service.refreshList();
  ASSERT_TRUE(spy.wait(2000));  // 排队信号需事件循环

  ASSERT_EQ(spy.count(), 1);
  const auto page = spy.at(0).at(0).value<alg::ProblemListPage>();
  EXPECT_EQ(page.problems.size(), 1);
  EXPECT_EQ(provider.listCalls, 1);
}

TEST(ProblemServiceTest, OpenProblemEmitsDetailReadyAndCaches) {
  FakeProvider provider;
  provider.detailResult = makeDetail("two-sum");

  alg::ProblemService service(&provider);
  QSignalSpy spy(&service, &alg::ProblemService::detailReady);

  service.openProblem("two-sum");
  ASSERT_TRUE(spy.wait(2000));
  ASSERT_EQ(spy.count(), 1);
  EXPECT_EQ(spy.at(0).at(0).value<alg::ProblemDetail>().titleSlug, "two-sum");
  EXPECT_TRUE(service.cachedDetail("two-sum") != nullptr);

  // 第二次打开命中缓存，不再调 Provider
  service.openProblem("two-sum");
  EXPECT_EQ(spy.count(), 2);  // 缓存直发 detailReady
  EXPECT_EQ(provider.detailCalls, 1);
}

TEST(ProblemServiceTest, EmptyDetailEmitsNothingWhenProviderReturnsInvalid) {
  FakeProvider provider;
  provider.detailResult = makeDetail("two-sum");

  alg::ProblemService service(&provider);
  QSignalSpy spy(&service, &alg::ProblemService::detailReady);
  service.openProblem("two-sum");  // 正常入缓存
  ASSERT_TRUE(spy.wait(2000));
  EXPECT_EQ(spy.count(), 1);
  EXPECT_TRUE(service.cachedDetail("two-sum") != nullptr);

  // 远端失败：全新 service（无缓存）收到无效详情 → 不发信号
  provider.validDetail = false;
  provider.detailResult = {};
  const int callsBefore = provider.detailCalls;

  alg::ProblemService service2(&provider);
  QSignalSpy spy2(&service2, &alg::ProblemService::detailReady);
  service2.openProblem("two-sum");
  QTest::qWait(50);
  EXPECT_EQ(spy2.count(), 0);  // 无缓存且远端空 → 不发
  EXPECT_EQ(provider.detailCalls, callsBefore + 1);
}

TEST(ProblemServiceTest, RefreshListWritesPersistentCache) {
  FakeProvider provider;
  provider.listResult.totalNum = 5;
  provider.listResult.problems = {makeProblem("1", "two-sum")};

  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("service_cache.db")));
  alg::ProblemCache cache(&store);

  alg::ProblemService service(&provider, &cache);
  QSignalSpy spy(&service, &alg::ProblemService::listReady);
  service.refreshList();
  ASSERT_TRUE(spy.wait(2000));
  ASSERT_EQ(cache.list().size(), 1);
  EXPECT_EQ(cache.list().at(0).titleSlug, "two-sum");
}

TEST(ProblemServiceTest, UsesFreshPersistentCacheWithoutRemoteRequest) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("service_cache.db")));
  alg::ProblemCache cache(&store);

  FakeProvider online;
  online.listResult.problems = {makeProblem("1", "two-sum")};
  alg::ProblemService first(&online, &cache);
  QSignalSpy firstSpy(&first, &alg::ProblemService::listReady);
  first.refreshList();
  ASSERT_TRUE(firstSpy.wait(2000));

  FakeProvider offline;  // 远端失败
  alg::ProblemService second(&offline, &cache);
  QSignalSpy spy(&second, &alg::ProblemService::listReady);
  second.refreshList();
  QTest::qWait(50);                 // 秒开缓存 + 状态快照失败不再发第二次
  EXPECT_EQ(offline.listCalls, 0);  // 不走 GraphQL 列表
  EXPECT_EQ(offline.statusCalls, 1);
  ASSERT_EQ(spy.count(), 1);
  EXPECT_EQ(spy.at(0).at(0).value<alg::ProblemListPage>().problems.size(), 1);
}

TEST(ProblemServiceTest, FallsBackToStaleCacheWhenRemoteListEmpty) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("service_cache.db")));
  alg::ProblemCache cache(&store);

  FakeProvider online;
  online.listResult.problems = {makeProblem("1", "two-sum")};
  alg::ProblemService first(&online, &cache);
  QSignalSpy firstSpy(&first, &alg::ProblemService::listReady);
  first.refreshList();
  ASSERT_TRUE(firstSpy.wait(2000));

  // 过期缓存：刷新时间改为 25 小时前（v2 freshness 键）。
  ASSERT_TRUE(
      store.exec("UPDATE settings SET value='2020-01-01T00:00:00.000Z' "
                 "WHERE key='problem_list_fetched_at_v2'"));

  // V1.9：非 force 时状态快照失败只保留已展示的缓存，不再自动全量 GraphQL。
  FakeProvider offline;
  alg::ProblemService second(&offline, &cache);
  QSignalSpy spy(&second, &alg::ProblemService::listReady);
  QSignalSpy failSpy(&second, &alg::ProblemService::networkFailed);
  second.refreshList();
  QTest::qWait(50);  // 秒开发出 listReady；状态失败不再发第二次
  EXPECT_EQ(offline.listCalls, 0);
  EXPECT_EQ(offline.statusCalls, 1);
  ASSERT_EQ(spy.count(), 1);
  EXPECT_EQ(spy.at(0).at(0).value<alg::ProblemListPage>().problems.size(), 1);
  EXPECT_EQ(failSpy.count(), 0);
}

TEST(ProblemServiceTest, OpenProblemFetchesWhenOnlyListCacheExists) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("service_cache.db")));
  alg::ProblemCache cache(&store);
  ASSERT_TRUE(cache.putList({makeProblem("11", "container-with-most-water")}));

  FakeProvider online;
  online.detailResult = makeDetail("container-with-most-water");
  online.detailResult.frontendId = "11";
  online.detailResult.questionId = "11";
  online.detailResult.titleSlug = "container-with-most-water";
  alg::ProblemService service(&online, &cache);
  QSignalSpy spy(&service, &alg::ProblemService::detailReady);
  service.openProblem("container-with-most-water");
  ASSERT_TRUE(spy.wait(2000));
  EXPECT_EQ(online.detailCalls, 1);
  ASSERT_EQ(spy.count(), 1);
  EXPECT_FALSE(spy.at(0).at(0).value<alg::ProblemDetail>().codeSnippets.isEmpty());
}

TEST(ProblemServiceTest, OpenProblemFallsBackToPersistentCacheWhenRemoteFails) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("service_cache.db")));
  alg::ProblemCache cache(&store);

  FakeProvider online;
  online.detailResult = makeDetail("two-sum");
  alg::ProblemService first(&online, &cache);
  QSignalSpy firstSpy(&first, &alg::ProblemService::detailReady);
  first.openProblem("two-sum");
  ASSERT_TRUE(firstSpy.wait(2000));
  EXPECT_TRUE(cache.hasDetail("two-sum"));

  // 详情缓存过期 → 触发远端刷新，失败后回退旧缓存。
  ASSERT_TRUE(
      store.exec("UPDATE problem_cache SET fetched_at='2020-01-01T00:00:00.000Z' "
                 "WHERE title_slug='two-sum'"));

  FakeProvider offline;
  offline.validDetail = false;
  offline.detailResult = {};
  alg::ProblemService second(&offline, &cache);
  QSignalSpy spy(&second, &alg::ProblemService::detailReady);
  second.openProblem("two-sum");
  ASSERT_TRUE(spy.wait(2000));
  ASSERT_EQ(spy.count(), 1);
  EXPECT_EQ(spy.at(0).at(0).value<alg::ProblemDetail>().titleSlug, "two-sum");
  EXPECT_EQ(offline.detailCalls, 1);
}

TEST(ProblemServiceTest, RefreshListForceRefreshesStatusAndEmitsCache) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("service_cache.db")));
  alg::ProblemCache cache(&store);

  FakeProvider online;
  online.listResult.problems = {makeProblem("1", "two-sum")};
  online.listResult.totalNum = 1;
  alg::ProblemService first(&online, &cache);
  QSignalSpy firstSpy(&first, &alg::ProblemService::listReady);
  first.refreshList();
  ASSERT_TRUE(firstSpy.wait(2000));  // 写缓存，列表新鲜

  // V1.9：force 不再盲目全量分页——先状态快刷（1 请求），无新题则直接发缓存
  FakeProvider secondProvider;
  secondProvider.statusPage.ok = true;
  secondProvider.statusPage.totalNum = 1;  // 与本地一致：无新题
  secondProvider.statusPage.items = {{QStringLiteral("1"), QStringLiteral("AC")}};
  alg::ProblemService second(&secondProvider, &cache);

  QSignalSpy forceSpy(&second, &alg::ProblemService::listReady);
  second.refreshList(true);
  QTRY_VERIFY_WITH_TIMEOUT(forceSpy.count() >= 2, 2000);
  EXPECT_EQ(secondProvider.statusCalls, 1);  // 状态快刷执行
  EXPECT_EQ(secondProvider.listCalls, 0);    // 无新题 → 不再全量分页
  const auto page = forceSpy.last().at(0).value<alg::ProblemListPage>();
  ASSERT_EQ(page.problems.size(), 1);
  EXPECT_EQ(page.problems.at(0).status, QStringLiteral("AC"));  // ✅ 已刷新进缓存
}

TEST(ProblemServiceTest, UnchangedOnlineStatusDoesNotEmitCachedListTwice) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("service_cache.db")));
  alg::ProblemCache cache(&store);
  ASSERT_TRUE(cache.putList({makeProblem("1", "two-sum")}));

  FakeProvider provider;
  provider.statusPage.ok = true;
  provider.statusPage.totalNum = 1;
  provider.statusPage.items = {{QStringLiteral("1"), QString(), QStringLiteral("two-sum")}};

  alg::ProblemService service(&provider, &cache);
  QSignalSpy spy(&service, &alg::ProblemService::listReady);
  service.refreshList(true);
  QTest::qWait(100);

  EXPECT_EQ(provider.statusCalls, 1);
  EXPECT_EQ(provider.listCalls, 0);
  ASSERT_EQ(spy.count(), 1);  // 仅启动时的缓存快路径，无变化不重读整表
  EXPECT_TRUE(spy.at(0).at(0).value<alg::ProblemListPage>().problems.at(0).status.isEmpty());
}

TEST(ProblemServiceTest, IncrementalFetchAppendsNewProblems) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("service_cache.db")));
  alg::ProblemCache cache(&store);
  ASSERT_TRUE(cache.putList({makeProblem("1", "two-sum")}));
  ASSERT_EQ(cache.problemCount(), 1);

  FakeProvider provider;
  provider.statusPage.ok = true;
  alg::ProblemStatusItem oldItem;
  oldItem.frontendId = QStringLiteral("1");
  oldItem.status = QStringLiteral("AC");
  oldItem.titleSlug = QStringLiteral("two-sum");
  alg::ProblemStatusItem newItem;
  newItem.frontendId = QStringLiteral("2");
  newItem.titleSlug = QStringLiteral("add-two-numbers");
  newItem.title = QStringLiteral("Add Two Numbers");
  newItem.difficulty = QStringLiteral("medium");
  provider.statusPage.items = {oldItem, newItem};
  Problem summary = makeProblem("2", "add-two-numbers");
  summary.titleCn = QStringLiteral("两数相加");
  summary.difficulty = QStringLiteral("medium");
  provider.summaryResult.problems = {summary};
  provider.summaryResult.attempted = true;

  alg::ProblemService service(&provider, &cache);
  QSignalSpy spy(&service, &alg::ProblemService::listReady);
  service.refreshList();
  QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 3, 2000);
  EXPECT_EQ(provider.statusCalls, 1);
  EXPECT_EQ(provider.summaryCalls, 1);
  ASSERT_EQ(provider.requestedSummarySlugs.size(), 1);
  EXPECT_EQ(provider.requestedSummarySlugs.at(0), QStringLiteral("add-two-numbers"));
  EXPECT_EQ(provider.listCalls, 0);  // 不走 GraphQL 全量/skip 续翻
  const auto page = spy.last().at(0).value<alg::ProblemListPage>();
  ASSERT_EQ(page.problems.size(), 2);  // 旧题 + 新题合并
  EXPECT_EQ(page.problems.at(0).status, QStringLiteral("AC"));
  EXPECT_EQ(page.problems.at(1).titleCn, QStringLiteral("两数相加"));
}

TEST(ProblemServiceTest, PaidNewcomerSkipsSummaryAndStaysBlocked) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("service_cache.db")));
  alg::ProblemCache cache(&store);
  ASSERT_TRUE(cache.putList({makeProblem("1", "two-sum")}));
  FakeProvider provider;
  provider.statusPage.ok = true;
  provider.statusPage.items = {{QStringLiteral("1"), QString(), QStringLiteral("two-sum")},
                               {QStringLiteral("9001"), QString(), QStringLiteral("member-demo"),
                                QStringLiteral("Member Demo"), QStringLiteral("hard"), true}};
  alg::ProblemService service(&provider, &cache);
  QSignalSpy listSpy(&service, &alg::ProblemService::listReady);
  QSignalSpy failedSpy(&service, &alg::ProblemService::networkFailed);
  service.refreshList();
  QTRY_VERIFY_WITH_TIMEOUT(listSpy.count() >= 3, 2000);
  EXPECT_EQ(provider.summaryCalls, 0);
  EXPECT_EQ(failedSpy.count(), 0);
  EXPECT_TRUE(service.isPaidOnly(QStringLiteral("member-demo")));
  QSignalSpy detailSpy(&service, &alg::ProblemService::detailReady);
  service.openProblem(QStringLiteral("member-demo"));
  EXPECT_EQ(detailSpy.count(), 0);
  EXPECT_EQ(provider.detailCalls, 0);
}

TEST(ProblemServiceTest, SummaryRejectionKeepsMetadataWithoutGlobalNetworkFailure) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("service_cache.db")));
  alg::ProblemCache cache(&store);
  ASSERT_TRUE(cache.putList({makeProblem("1", "two-sum")}));
  FakeProvider provider;
  provider.statusPage.ok = true;
  provider.statusPage.items = {{QStringLiteral("1"), QString(), QStringLiteral("two-sum")},
                               {QStringLiteral("2"), QString(), QStringLiteral("new-free-problem"),
                                QStringLiteral("New Free Problem"), QStringLiteral("easy")}};
  provider.summaryResult.attempted = true;
  provider.summaryResult.failedSlugs = {QStringLiteral("new-free-problem")};
  alg::ProblemService service(&provider, &cache);
  QSignalSpy listSpy(&service, &alg::ProblemService::listReady);
  QSignalSpy failedSpy(&service, &alg::ProblemService::networkFailed);
  service.refreshList();
  QTRY_VERIFY_WITH_TIMEOUT(listSpy.count() >= 3, 2000);
  EXPECT_EQ(provider.summaryCalls, 1);
  EXPECT_EQ(failedSpy.count(), 0);
  const auto page = listSpy.last().at(0).value<alg::ProblemListPage>();
  ASSERT_EQ(page.problems.size(), 2);
  EXPECT_EQ(page.problems.at(1).title, QStringLiteral("New Free Problem"));
  EXPECT_EQ(page.problems.at(1).difficulty, QStringLiteral("easy"));
}

TEST(ProblemServiceTest, SummaryTransportFailureEmitsOneNoticeAfterCache) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("service_cache.db")));
  alg::ProblemCache cache(&store);
  ASSERT_TRUE(cache.putList({makeProblem("1", "two-sum")}));
  FakeProvider provider;
  provider.statusPage.ok = true;
  provider.statusPage.items = {
      {QStringLiteral("1"), QString(), QStringLiteral("two-sum")},
      {QStringLiteral("2"), QString(), QStringLiteral("new-free-problem")}};
  provider.summaryResult.attempted = true;
  provider.summaryResult.failedSlugs = {QStringLiteral("new-free-problem")};
  provider.summaryResult.retryableFailure = true;
  alg::ProblemService service(&provider, &cache);
  QSignalSpy listSpy(&service, &alg::ProblemService::listReady);
  QSignalSpy failedSpy(&service, &alg::ProblemService::networkFailed);
  service.refreshList();
  QTRY_VERIFY_WITH_TIMEOUT(listSpy.count() >= 3, 2000);
  EXPECT_EQ(failedSpy.count(), 1);
  const auto page = listSpy.last().at(0).value<alg::ProblemListPage>();
  ASSERT_EQ(page.problems.size(), 2);
  EXPECT_EQ(page.problems.at(1).title, QStringLiteral("new-free-problem"));
  EXPECT_EQ(page.problems.at(1).titleSlug, QStringLiteral("new-free-problem"));
}

TEST(ProblemServiceTest, ManyNewProblemsFallsBackToFullFetch) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("service_cache.db")));
  alg::ProblemCache cache(&store);
  ASSERT_TRUE(cache.putList({makeProblem("1", "two-sum")}));

  FakeProvider provider;
  provider.statusPage.ok = true;
  alg::ProblemStatusItem known;
  known.frontendId = QStringLiteral("1");
  known.titleSlug = QStringLiteral("two-sum");
  provider.statusPage.items.push_back(known);
  for (int i = 2; i <= 302; ++i) {
    alg::ProblemStatusItem item;
    item.frontendId = QString::number(i);
    item.titleSlug = QStringLiteral("p%1").arg(i);
    item.title = item.titleSlug;
    provider.statusPage.items.push_back(item);
  }
  provider.listResult.totalNum = 302;
  provider.listResult.problems = {makeProblem("1", "two-sum")};

  alg::ProblemService service(&provider, &cache);
  QSignalSpy spy(&service, &alg::ProblemService::listReady);
  service.refreshList();
  QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 2, 2000);
  EXPECT_EQ(provider.statusCalls, 1);
  EXPECT_EQ(provider.listCalls, 1);  // 走全量（fetchAllProblems 默认退化单页）
  EXPECT_EQ(provider.summaryCalls, 0);
}

TEST(ProblemServiceTest, AnonymousStatusRefreshKeepsCachedMarks) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("service_cache.db")));
  alg::ProblemCache cache(&store);
  Problem solved = makeProblem("1", "two-sum");
  solved.status = QStringLiteral("AC");
  ASSERT_TRUE(cache.putList({solved}));

  // 匿名/未登录：状态接口全空 → 保护已有 ✅，不误清
  FakeProvider provider;
  provider.statusPage.ok = true;
  provider.statusPage.totalNum = 1;
  provider.statusPage.items = {{QStringLiteral("1"), QString()}};

  alg::ProblemService service(&provider, &cache);
  QSignalSpy spy(&service, &alg::ProblemService::listReady);
  service.refreshList();
  QTest::qWait(100);
  ASSERT_EQ(spy.count(), 1);  // 保留状态且没有实际变化，不再重发整份缓存
  const auto page = spy.last().at(0).value<alg::ProblemListPage>();
  ASSERT_EQ(page.problems.size(), 1);
  EXPECT_EQ(page.problems.at(0).status, QStringLiteral("AC"));  // ✅ 保留
}

TEST(ProblemServiceTest, PartialResultEmitsListReadyAndNetworkFailed) {
  FakeProvider provider;
  provider.useAllOverride = true;
  provider.allResult.problems = {makeProblem("1", "two-sum")};
  provider.allResult.complete = false;  // 分页中途失败（H2）

  alg::ProblemService service(&provider);
  QSignalSpy spy(&service, &alg::ProblemService::listReady);
  QSignalSpy failSpy(&service, &alg::ProblemService::networkFailed);
  service.refreshList();
  ASSERT_TRUE(spy.wait(2000));
  ASSERT_EQ(spy.count(), 1);
  EXPECT_EQ(spy.at(0).at(0).value<alg::ProblemListPage>().problems.size(), 1);
  // 不完整结果仍提示网络失败，且不覆盖缓存（H2）。
  ASSERT_EQ(failSpy.count(), 1);
}

TEST(ProblemServiceTest, EmitsListProgress) {
  FakeProvider provider;
  provider.useAllOverride = true;
  provider.allResult.problems = {makeProblem("1", "two-sum")};
  provider.allResult.complete = true;

  alg::ProblemService service(&provider);
  QSignalSpy progressSpy(&service, &alg::ProblemService::listProgress);
  QSignalSpy readySpy(&service, &alg::ProblemService::listReady);
  service.refreshList();
  ASSERT_TRUE(readySpy.wait(2000));
  ASSERT_EQ(progressSpy.count(), 1);  // M8：Provider 回调 → listProgress 信号
  EXPECT_EQ(progressSpy.at(0).at(0).toInt(), 1);
  EXPECT_EQ(progressSpy.at(0).at(1).toInt(), 1);
}

TEST(ProblemServiceTest, KnownPaidProblemBlocksBeforeDetailOrProvider) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("service_cache.db")));
  alg::ProblemCache cache(&store);
  Problem paid = makeProblem("9001", "member-demo");
  paid.paidOnly = true;
  ASSERT_TRUE(cache.putList({paid}));
  // 旧版本题面即使残留，也不得命中内存/持久详情。
  ASSERT_TRUE(
      store.exec("UPDATE problem_cache SET question_id='9001',"
                 " description='<p>legacy paid text</p>', examples_json='[]'"
                 " WHERE title_slug='member-demo'"));

  FakeProvider provider;
  provider.detailResult = makeDetail("member-demo");
  alg::ProblemService service(&provider, &cache);
  QSignalSpy detailSpy(&service, &alg::ProblemService::detailReady);
  QSignalSpy blockedSpy(&service, &alg::ProblemService::paidContentBlocked);
  service.openProblem("member-demo");

  EXPECT_EQ(blockedSpy.count(), 1);
  EXPECT_EQ(blockedSpy.at(0).at(0).toString(), QStringLiteral("member-demo"));
  EXPECT_EQ(detailSpy.count(), 0);
  EXPECT_EQ(provider.detailCalls, 0);
  EXPECT_EQ(service.cachedDetail("member-demo"), nullptr);
  EXPECT_TRUE(service.isPaidOnly("member-demo"));
}

TEST(ProblemServiceTest, ListResultFeedsPaidProblemGuardWithoutCache) {
  FakeProvider provider;
  Problem paid = makeProblem("9001", "member-demo");
  paid.paidOnly = true;
  provider.listResult.totalNum = 1;
  provider.listResult.problems = {paid};
  provider.detailResult = makeDetail("member-demo");
  alg::ProblemService service(&provider);
  QSignalSpy listSpy(&service, &alg::ProblemService::listReady);
  service.refreshList();
  ASSERT_TRUE(listSpy.wait(2000));

  QSignalSpy detailSpy(&service, &alg::ProblemService::detailReady);
  QSignalSpy blockedSpy(&service, &alg::ProblemService::paidContentBlocked);
  service.openProblem("member-demo");
  EXPECT_EQ(blockedSpy.count(), 1);
  EXPECT_EQ(detailSpy.count(), 0);
  EXPECT_EQ(provider.detailCalls, 0);
}

TEST(ProblemServiceTest, RemotePaidDetailIsBlockedAndNeverCached) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  alg::SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("service_cache.db")));
  alg::ProblemCache cache(&store);
  ASSERT_TRUE(cache.putList({makeProblem("9001", "member-demo")}));

  FakeProvider provider;
  provider.detailResult = makeDetail("member-demo");
  provider.detailResult.frontendId = "9001";
  provider.detailResult.questionId = "9001";
  provider.detailResult.paidOnly = true;
  alg::ProblemService service(&provider, &cache);
  QSignalSpy detailSpy(&service, &alg::ProblemService::detailReady);
  QSignalSpy blockedSpy(&service, &alg::ProblemService::paidContentBlocked);
  service.openProblem("member-demo");
  ASSERT_TRUE(blockedSpy.wait(2000));

  EXPECT_EQ(provider.detailCalls, 1);
  EXPECT_EQ(detailSpy.count(), 0);
  EXPECT_EQ(service.cachedDetail("member-demo"), nullptr);
  EXPECT_FALSE(cache.hasDetail("member-demo"));
  EXPECT_TRUE(cache.isPaidOnly("member-demo"));

  // 第二次打开直接阻断，不再请求远端。
  service.openProblem("member-demo");
  EXPECT_EQ(blockedSpy.count(), 2);
  EXPECT_EQ(provider.detailCalls, 1);
}

}  // namespace
