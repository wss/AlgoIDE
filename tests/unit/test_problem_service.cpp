#include <QEventLoop>
#include <QFuture>
#include <QFutureWatcher>
#include <QSignalSpy>
#include <QTest>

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
  QTest::qWait(50);                 // 缓存命中路径同步发信号
  EXPECT_EQ(offline.listCalls, 0);  // 缓存 24h 内新鲜，不再请求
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

  // 过期缓存：刷新时间改为 25 小时前。
  ASSERT_TRUE(
      store.exec("UPDATE settings SET value='2020-01-01T00:00:00.000Z' "
                 "WHERE key='problem_list_fetched_at'"));

  FakeProvider offline;  // 远端失败（空结果）
  alg::ProblemService second(&offline, &cache);
  QSignalSpy spy(&second, &alg::ProblemService::listReady);
  QSignalSpy failSpy(&second, &alg::ProblemService::networkFailed);
  second.refreshList();
  ASSERT_TRUE(spy.wait(2000));
  EXPECT_EQ(offline.listCalls, 1);
  ASSERT_EQ(spy.count(), 1);
  EXPECT_EQ(spy.at(0).at(0).value<alg::ProblemListPage>().problems.size(), 1);
  ASSERT_EQ(failSpy.count(), 1);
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

}  // namespace
