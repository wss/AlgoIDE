#pragma once

#include <QFutureWatcher>
#include <QObject>
#include <QTimer>
#include <QVector>

#include "common/submission.h"
#include "core/problem_provider.h"

namespace alg {

class SqliteStore;

// 本地提交记录（submission 表行，TDD 8.2）
struct SubmissionRecord {
  int id = -1;             // 表主键
  int workspaceId = -1;    // workspace 表主键
  QString problemId;       // frontendId（展示用）
  QString titleSlug;
  QString status;          // Pending / Accepted / Wrong Answer / ... / Timeout
  QString detail;          // 判题详情 JSON
  QString submittedAt;
  QString judgedAt;
};

// 判题状态展示名（TDD 8.2 status 取值；未知码回退状态文案）
QString judgeStatusName(JudgeStatus status);

// 提交服务（TDD 6.9）状态机：
//   Idle ──submit──▶ Submitting ──提交成功──▶ Waiting
//   Waiting：fastPollDelayMs 后首轮快轮询，未出结果则每 pollIntervalMs 一轮，
//            最多 maxPollRetries 轮（不含首轮；PRD 8.6 / TDD 6.9 基线 60s×5）
//     ├─ 判题完成 ─▶ Done（AC 或 WA/TLE/MLE/RE/CE，经 resultReady 分发）
//     ├─ 轮询超限 ─▶ Timeout（停止轮询，本地保留记录，可 resubmit）
//     └─ 网络失败 ─▶ Error（可 resubmit）
// 轮询由 QTimer 驱动（TDD 10）；提交/轮询异步结果经信号回调用线程。
// 落库（submission 表，TDD 8.2）：提交成功即 INSERT（status=Pending），
// 判题完成/超时 UPDATE；提交失败不落库（TDD 6.10 提交失败策略）。
class SubmissionService : public QObject {
  Q_OBJECT
 public:
  enum class State { Idle, Submitting, Waiting, Done, Timeout, Error };

  struct Config {
    int fastPollDelayMs = 2000;   // 提交成功后首轮轮询延迟（判题实测秒级，M3 回填 TDD 6.9）
    int pollIntervalMs = 60000;   // 慢轮询间隔（PRD 8.6 基线）
    int maxPollRetries = 5;       // 慢轮询上限（不含首轮快轮询）
    int requestTimeoutMs = 20000;
  };

  SubmissionService(IProblemProvider* provider, SqliteStore* store, QObject* parent = nullptr);

  void setConfig(const Config& config) { config_ = config; }
  State state() const { return state_; }

  // 提交：Submission 走 provider；problemId 为 frontendId（展示/落库用），
  // workspaceId 为 workspace 表主键（submission.workspace_id 字段）。
  void submit(const Submission& submission, const QString& problemId, int workspaceId);
  // 重提最近一次提交（Timeout / Error 后可用）。
  void resubmit();

  // 读某工作区的提交历史（按时间倒序）。
  QVector<SubmissionRecord> loadHistory(int workspaceId) const;

 signals:
  void stateChanged(alg::SubmissionService::State state);
  // 判题完成（Done / Timeout 均发，record 已含最终 status 与详情）
  void resultReady(const alg::SubmissionRecord& record);
  void errorOccurred(int errorCode, const QString& message);

 private:
  void setState(State state);
  int insertPending(const SubmissionRecord& rec);
  void updateRecord(const SubmissionRecord& rec);
  void schedulePoll();
  void onPollFinished();
  void finishDone(const JudgeResult& result);
  void finishTimeout();
  void fail(int errorCode, const QString& message);

  IProblemProvider* provider_ = nullptr;
  SqliteStore* store_ = nullptr;
  Config config_;
  State state_ = State::Idle;

  Submission lastSubmission_;
  QString lastProblemId_;
  int lastWorkspaceId_ = -1;
  QString submissionId_;
  int pollCount_ = 0;
  SubmissionRecord currentRecord_;

  QFutureWatcher<SubmitResponse>* submitWatcher_ = nullptr;
  QFutureWatcher<JudgeResult>* pollWatcher_ = nullptr;
  QTimer* pollTimer_ = nullptr;
};

}  // namespace alg
