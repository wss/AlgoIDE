#include "core/submission_service.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include "common/error_codes.h"
#include "infra/log_service.h"
#include "infra/sqlite_store.h"

namespace alg {

namespace {

QString nowIso() {
  // 审计 M10：统一 UTC 时间戳（此前 +08:00 硬编码在非东八区系统产生错误时间）
  return QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss.zzzZ"));
}

QString judgeDetailJson(const JudgeResult& r) {
  const QJsonObject obj{
      {"statusCode", r.statusCode},
      {"statusMsg", r.statusMsg},
      {"totalCorrect", r.totalCorrect},
      {"totalTestcases", r.totalTestcases},
      {"runtime", r.statusRuntime},
      {"memory", r.memory},
      {"codeOutput", r.codeOutput},
      {"codeAnswer", r.codeAnswer},
      {"compileError", r.compileError},
      {"runtimeError", r.runtimeError},
  };
  return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

}  // namespace

QString judgeStatusName(JudgeStatus status) {
  switch (status) {
    case JudgeStatus::Accepted:
      return QStringLiteral("Accepted");
    case JudgeStatus::WrongAnswer:
      return QStringLiteral("Wrong Answer");
    case JudgeStatus::MemoryLimitExceeded:
      return QStringLiteral("Memory Limit Exceeded");
    case JudgeStatus::RuntimeError:
      return QStringLiteral("Runtime Error");
    case JudgeStatus::CompileError:
      return QStringLiteral("Compile Error");
    case JudgeStatus::TimeLimitExceeded:
      return QStringLiteral("Time Limit Exceeded");
    default:
      return QStringLiteral("Unknown");
  }
}

SubmissionService::SubmissionService(IProblemProvider* provider, SqliteStore* store,
                                     QObject* parent)
    : QObject(parent), provider_(provider), store_(store) {
  pollTimer_ = new QTimer(this);
  pollTimer_->setSingleShot(true);
  QObject::connect(pollTimer_, &QTimer::timeout, this, [this] {
    QFuture<JudgeResult> future = provider_->pollSubmission(submissionId_);
    if (!pollWatcher_) {
      pollWatcher_ = new QFutureWatcher<JudgeResult>(this);
      QObject::connect(pollWatcher_, &QFutureWatcher<JudgeResult>::finished, this,
                       &SubmissionService::onPollFinished);
    }
    pollWatcher_->setFuture(future);
  });

  submitWatcher_ = new QFutureWatcher<SubmitResponse>(this);
  QObject::connect(submitWatcher_, &QFutureWatcher<SubmitResponse>::finished, this, [this] {
    // 审计 M6：代数校验——cancel/新提交后丢弃过期结果
    if (generation_ != currentGen_) return;
    const SubmitResponse resp = submitWatcher_->result();
    if (!resp.ok) {
      // 审计 M4：提交失败分级（传输错误 / 服务端 HTTP 错误 / 业务拒绝）
      const int code = resp.errorCode != 0 ? resp.errorCode
                                           : static_cast<int>(err::Code::Network);
      QString message = err::errorText(code);
      if (code == static_cast<int>(err::Code::ServerError) && resp.httpStatus > 0)
        message = tr("服务器错误（HTTP %1，0xE00C）").arg(resp.httpStatus);
      fail(code, message);
      return;
    }
    submissionId_ = resp.submissionId;
    currentRecord_ = {};
    currentRecord_.workspaceId = lastWorkspaceId_;
    currentRecord_.problemId = lastProblemId_;
    currentRecord_.titleSlug = lastSubmission_.titleSlug;
    currentRecord_.status = QStringLiteral("Pending");
    currentRecord_.submittedAt = nowIso();
    currentRecord_.id = insertPending(currentRecord_);
    if (currentRecord_.id < 0)
      LOG_WARN("submission pending insert failed (store unavailable)");
    setState(State::Waiting);
    pollTimer_->start(config_.fastPollDelayMs);
  });
}

void SubmissionService::setState(State state) {
  if (state_ == state) return;
  state_ = state;
  emit stateChanged(state);
}

void SubmissionService::setPollConfig(int fastPollDelayMs, int pollIntervalMs,
                                      int maxPollRetries) {
  config_.fastPollDelayMs = fastPollDelayMs;
  config_.pollIntervalMs = pollIntervalMs;
  config_.maxPollRetries = maxPollRetries;
}

void SubmissionService::submit(const Submission& submission, const QString& problemId,
                               int workspaceId) {
  if (state_ == State::Submitting || state_ == State::Waiting) return;
  lastSubmission_ = submission;
  lastProblemId_ = problemId;
  lastWorkspaceId_ = workspaceId;
  submissionId_.clear();
  pollCount_ = 0;
  currentGen_ = ++generation_;  // 审计 M6：新链路代数

  setState(State::Submitting);
  submitWatcher_->setFuture(provider_->submit(submission));
}

void SubmissionService::resubmit() {
  if (lastSubmission_.titleSlug.isEmpty()) return;
  submit(lastSubmission_, lastProblemId_, lastWorkspaceId_);
}

void SubmissionService::cancel() {
  // 审计 M6：切换题目时取消在途提交/轮询；代数递增使过期异步结果全部丢弃
  ++generation_;
  if (pollTimer_) pollTimer_->stop();
  if (pollWatcher_) pollWatcher_->setFuture({});
  setState(State::Idle);
  LOG_INFO("submission cancelled (generation={})", generation_);
}

void SubmissionService::onPollFinished() {
  // 代数校验：cancel/新提交后丢弃过期轮询结果
  if (generation_ != currentGen_) return;
  const JudgeResult result = pollWatcher_->result();
  if (result.done) {
    finishDone(result);
    return;
  }
  // 审计 M3：判题轮询断网 ≠ 判题排队——中止轮询且不误报 Timeout，本地记录保持
  // Pending（服务器实际仍在判，用户可稍后重提）。
  if (result.networkError) {
    LOG_WARN("judge poll network error: submission={}", submissionId_.toStdString());
    setState(State::Error);
    emit errorOccurred(static_cast<int>(err::Code::Network),
                       tr("判题查询网络中断，结果待服务器完成后可重提"));
    return;
  }
  ++pollCount_;
  // 首轮快轮询 + maxPollRetries 轮慢轮询仍未出结果 → 判题超时（TDD 6.9）
  if (pollCount_ >= 1 + config_.maxPollRetries) {
    finishTimeout();
    return;
  }
  pollTimer_->start(config_.pollIntervalMs);
}

void SubmissionService::finishDone(const JudgeResult& result) {
  currentRecord_.status = judgeStatusName(result.judgeStatus());
  currentRecord_.detail = judgeDetailJson(result);
  currentRecord_.judgedAt = nowIso();
  updateRecord(currentRecord_);
  setState(State::Done);
  emit resultReady(currentRecord_);
  LOG_INFO("submission judged: {} ({})", currentRecord_.id, currentRecord_.status.toStdString());
}

void SubmissionService::finishTimeout() {
  currentRecord_.status = QStringLiteral("Timeout");
  currentRecord_.detail = QStringLiteral("{}");
  currentRecord_.judgedAt = nowIso();
  updateRecord(currentRecord_);
  setState(State::Timeout);
  emit resultReady(currentRecord_);
  LOG_INFO("submission poll timeout: {} (kept locally)", currentRecord_.id);
}

void SubmissionService::fail(int errorCode, const QString& message) {
  LOG_WARN("submission failed: {}", message.toStdString());
  setState(State::Error);
  emit errorOccurred(errorCode, message);
}

int SubmissionService::insertPending(const SubmissionRecord& rec) {
  if (!store_ || !store_->isOpen()) return -1;
  QSqlQuery query(store_->database());
  query.prepare(
      QStringLiteral("INSERT INTO submission(workspace_id, problem_id, source_code, status,"
                     " detail, submitted_at, judged_at)"
                     " VALUES(?, ?, ?, ?, ?, ?, NULL)"));
  query.addBindValue(rec.workspaceId);
  query.addBindValue(rec.problemId);
  query.addBindValue(lastSubmission_.code);
  query.addBindValue(rec.status);
  query.addBindValue(rec.detail);
  query.addBindValue(rec.submittedAt);
  if (!query.exec()) {
    LOG_ERROR("submission insert failed: {}", query.lastError().text().toStdString());
    return -1;
  }
  return query.lastInsertId().toInt();
}

void SubmissionService::updateRecord(const SubmissionRecord& rec) {
  if (!store_ || !store_->isOpen() || rec.id < 0) return;
  QSqlQuery query(store_->database());
  query.prepare(QStringLiteral("UPDATE submission SET status = ?, detail = ?, judged_at = ?"
                               " WHERE id = ?"));
  query.addBindValue(rec.status);
  query.addBindValue(rec.detail);
  query.addBindValue(rec.judgedAt);
  query.addBindValue(rec.id);
  if (!query.exec())
    LOG_ERROR("submission update failed: {}", query.lastError().text().toStdString());
}

QVector<SubmissionRecord> SubmissionService::loadHistory(int workspaceId) const {
  QVector<SubmissionRecord> records;
  if (!store_ || !store_->isOpen()) return records;
  QSqlQuery query(store_->database());
  query.prepare(QStringLiteral("SELECT id, workspace_id, problem_id, status, detail,"
                               " submitted_at, judged_at"
                               " FROM submission WHERE workspace_id = ? ORDER BY id DESC"));
  query.addBindValue(workspaceId);
  if (!query.exec()) {
    LOG_WARN("submission history query failed: {}", query.lastError().text().toStdString());
    return records;
  }
  while (query.next()) {
    SubmissionRecord r;
    r.id = query.value(0).toInt();
    r.workspaceId = query.value(1).toInt();
    r.problemId = query.value(2).toString();
    r.status = query.value(3).toString();
    r.detail = query.value(4).toString();
    r.submittedAt = query.value(5).toString();
    r.judgedAt = query.value(6).toString();
    records.push_back(std::move(r));
  }
  return records;
}

std::optional<SubmissionRecord> SubmissionService::loadRecord(int id) const {
  if (!store_ || !store_->isOpen() || id < 0) return std::nullopt;
  QSqlQuery query(store_->database());
  query.prepare(QStringLiteral(
      "SELECT id, workspace_id, problem_id, status, detail, submitted_at, judged_at,"
      " source_code FROM submission WHERE id = ?"));
  query.addBindValue(id);
  if (!query.exec() || !query.next()) return std::nullopt;
  SubmissionRecord r;
  r.id = query.value(0).toInt();
  r.workspaceId = query.value(1).toInt();
  r.problemId = query.value(2).toString();
  r.status = query.value(3).toString();
  r.detail = query.value(4).toString();
  r.submittedAt = query.value(5).toString();
  r.judgedAt = query.value(6).toString();
  r.sourceCode = query.value(7).toString();
  return r;
}

}  // namespace alg
