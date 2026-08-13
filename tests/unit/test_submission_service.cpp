#include <QEventLoop>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <QPromise>

#include <gtest/gtest.h>

#include "core/submission_service.h"
#include "infra/sqlite_store.h"

namespace {

using alg::JudgeResult;
using alg::JudgeStatus;
using alg::Session;
using alg::SqliteStore;
using alg::Submission;
using alg::SubmissionRecord;
using alg::SubmissionService;
using alg::SubmitResponse;

template <typename T>
QFuture<T> completed(T value) {
  QPromise<T> p;
  p.addResult(std::move(value));
  p.finish();
  return p.future();
}

// Fake Provider：submit 可配置成败；poll 返回预设结果并计数。
struct FakeProvider : alg::IProblemProvider {
  bool submitOk = true;
  QString submissionId = QStringLiteral("12345");
  JudgeResult pollResult;
  int submitCalls = 0;
  int pollCalls = 0;

  QFuture<alg::ProblemListPage> fetchProblems(const alg::ProblemQuery&) override {
    return completed(alg::ProblemListPage{});
  }
  QFuture<alg::ProblemDetail> fetchProblemDetail(const QString&) override {
    return completed(alg::ProblemDetail{});
  }
  QFuture<SubmitResponse> submit(const Submission&) override {
    ++submitCalls;
    SubmitResponse r;
    r.submissionId = submissionId;
    r.ok = submitOk;
    return completed(r);
  }
  QFuture<JudgeResult> pollSubmission(const QString&) override {
    ++pollCalls;
    return completed(pollResult);
  }
  QFuture<Session> validateSession() override { return completed(Session{}); }
};

JudgeResult makeAccepted() {
  JudgeResult r;
  r.state = QStringLiteral("SUCCESS");
  r.statusMsg = QStringLiteral("Accepted");
  r.statusCode = static_cast<int>(JudgeStatus::Accepted);
  r.totalCorrect = 63;
  r.totalTestcases = 63;
  r.statusRuntime = QStringLiteral("51 ms");
  r.memory = QStringLiteral("6.2 MB");
  r.done = true;
  return r;
}

Submission makeSubmission() {
  Submission s;
  s.titleSlug = QStringLiteral("two-sum");
  s.questionId = QStringLiteral("1");
  s.code = QStringLiteral("class Solution {};");
  return s;
}

// 等待服务到达指定状态（或 5s 超时）
void waitForState(SubmissionService& svc, SubmissionService::State state) {
  QEventLoop loop;
  QObject::connect(&svc, &SubmissionService::stateChanged, &loop,
                   [&](SubmissionService::State s) {
                     if (s == state) loop.quit();
                   });
  QTimer::singleShot(5000, &loop, &QEventLoop::quit);
  loop.exec();
}

// 等待 resultReady 一次，返回记录
SubmissionRecord waitForResult(SubmissionService& svc) {
  SubmissionRecord record;
  QEventLoop loop;
  QObject::connect(&svc, &SubmissionService::resultReady, &loop,
                   [&](const SubmissionRecord& r) {
                     record = r;
                     loop.quit();
                   });
  QTimer::singleShot(5000, &loop, &QEventLoop::quit);
  loop.exec();
  return record;
}

SubmissionService::Config fastConfig() {
  SubmissionService::Config c;
  c.fastPollDelayMs = 1;
  c.pollIntervalMs = 1;
  c.maxPollRetries = 2;  // 超时判定：首轮 + 2 轮慢轮询
  return c;
}

}  // namespace

TEST(SubmissionServiceTest, SubmitsAndJudgesAccepted) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("sub_test.db")));

  FakeProvider provider;
  provider.pollResult = makeAccepted();
  SubmissionService service(&provider, &store);
  service.setConfig(fastConfig());

  QSignalSpy stateSpy(&service, &SubmissionService::stateChanged);
  service.submit(makeSubmission(), QStringLiteral("1"), /*workspaceId=*/7);
  const SubmissionRecord record = waitForResult(service);

  EXPECT_EQ(service.state(), SubmissionService::State::Done);
  EXPECT_EQ(record.status, QStringLiteral("Accepted"));
  EXPECT_FALSE(record.judgedAt.isEmpty());
  EXPECT_EQ(record.problemId, QStringLiteral("1"));
  EXPECT_EQ(provider.submitCalls, 1);
  EXPECT_EQ(provider.pollCalls, 1);
  // 状态序列包含 Submitting → Waiting → Done
  QList<QVariant> states;
  for (int i = 0; i < stateSpy.count(); ++i) states << stateSpy.at(i).at(0);
  EXPECT_TRUE(states.contains(static_cast<int>(SubmissionService::State::Submitting)));
  EXPECT_TRUE(states.contains(static_cast<int>(SubmissionService::State::Waiting)));
  EXPECT_TRUE(states.contains(static_cast<int>(SubmissionService::State::Done)));

  const auto history = service.loadHistory(7);
  ASSERT_EQ(history.size(), 1);
  EXPECT_EQ(history.at(0).status, QStringLiteral("Accepted"));
  EXPECT_TRUE(history.at(0).detail.contains(QStringLiteral("\"statusMsg\":\"Accepted\"")));
  EXPECT_FALSE(history.at(0).submittedAt.isEmpty());
}

TEST(SubmissionServiceTest, JudgesWrongAnswerWithDetail) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("sub_test.db")));

  FakeProvider provider;
  provider.pollResult.state = QStringLiteral("SUCCESS");
  provider.pollResult.statusMsg = QStringLiteral("Wrong Answer");
  provider.pollResult.statusCode = static_cast<int>(JudgeStatus::WrongAnswer);
  provider.pollResult.codeOutput = QStringLiteral("[0,1]");
  provider.pollResult.codeAnswer = QStringLiteral("[0,2]");
  provider.pollResult.done = true;

  SubmissionService service(&provider, &store);
  service.setConfig(fastConfig());
  service.submit(makeSubmission(), QStringLiteral("1"), 7);
  const SubmissionRecord record = waitForResult(service);

  EXPECT_EQ(record.status, QStringLiteral("Wrong Answer"));
  EXPECT_TRUE(record.detail.contains(QStringLiteral("\"codeAnswer\":\"[0,2]\"")));
  const auto history = service.loadHistory(7);
  ASSERT_EQ(history.size(), 1);
  EXPECT_EQ(history.at(0).status, QStringLiteral("Wrong Answer"));
}

TEST(SubmissionServiceTest, SubmitFailureKeepsNoRecord) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("sub_test.db")));

  FakeProvider provider;
  provider.submitOk = false;
  SubmissionService service(&provider, &store);
  service.setConfig(fastConfig());

  QSignalSpy errorSpy(&service, &SubmissionService::errorOccurred);
  service.submit(makeSubmission(), QStringLiteral("1"), 7);
  waitForState(service, SubmissionService::State::Error);

  EXPECT_EQ(service.state(), SubmissionService::State::Error);
  EXPECT_EQ(errorSpy.count(), 1);
  EXPECT_TRUE(service.loadHistory(7).isEmpty());
}

TEST(SubmissionServiceTest, TimeoutKeepsRecordLocally) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("sub_test.db")));

  FakeProvider provider;
  provider.pollResult.state = QStringLiteral("PENDING");  // 判题中，永不完成
  provider.pollResult.done = false;

  SubmissionService service(&provider, &store);
  service.setConfig(fastConfig());  // maxPollRetries=2 → 首轮 + 2 轮后超时
  service.submit(makeSubmission(), QStringLiteral("1"), 7);
  const SubmissionRecord record = waitForResult(service);

  EXPECT_EQ(service.state(), SubmissionService::State::Timeout);
  EXPECT_EQ(record.status, QStringLiteral("Timeout"));
  EXPECT_EQ(provider.pollCalls, 3);  // 1 快 + 2 慢

  const auto history = service.loadHistory(7);
  ASSERT_EQ(history.size(), 1);
  EXPECT_EQ(history.at(0).status, QStringLiteral("Timeout"));
  EXPECT_FALSE(history.at(0).judgedAt.isEmpty());
}

TEST(SubmissionServiceTest, ResubmitAfterTimeoutSucceeds) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("sub_test.db")));

  FakeProvider provider;
  provider.pollResult.state = QStringLiteral("PENDING");
  provider.pollResult.done = false;

  SubmissionService service(&provider, &store);
  service.setConfig(fastConfig());
  service.submit(makeSubmission(), QStringLiteral("1"), 7);
  waitForResult(service);
  EXPECT_EQ(service.state(), SubmissionService::State::Timeout);

  // 判题恢复 → resubmit 成功，历史 2 条（倒序：Accepted, Timeout）
  provider.pollResult = makeAccepted();
  service.resubmit();
  const SubmissionRecord record = waitForResult(service);
  EXPECT_EQ(record.status, QStringLiteral("Accepted"));
  EXPECT_EQ(provider.submitCalls, 2);

  const auto history = service.loadHistory(7);
  ASSERT_EQ(history.size(), 2);
  EXPECT_EQ(history.at(0).status, QStringLiteral("Accepted"));
  EXPECT_EQ(history.at(1).status, QStringLiteral("Timeout"));
}

TEST(SubmissionServiceTest, IgnoresSubmitWhileInFlight) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  SqliteStore store;
  ASSERT_TRUE(store.open(dir.filePath("sub_test.db")));

  FakeProvider provider;
  provider.pollResult.state = QStringLiteral("PENDING");
  provider.pollResult.done = false;

  SubmissionService service(&provider, &store);
  service.setConfig(fastConfig());
  service.submit(makeSubmission(), QStringLiteral("1"), 7);
  waitForState(service, SubmissionService::State::Waiting);

  // Waiting 期间重复提交被忽略（单飞）
  service.submit(makeSubmission(), QStringLiteral("1"), 7);
  EXPECT_EQ(provider.submitCalls, 1);
  waitForResult(service);
  EXPECT_EQ(service.state(), SubmissionService::State::Timeout);
  EXPECT_EQ(provider.submitCalls, 1);
}
