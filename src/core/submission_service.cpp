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
  return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss.zzz+08:00"));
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
    const SubmitResponse resp = submitWatcher_->result();
    if (!resp.ok) {
      fail(static_cast<int>(err::Code::Network), tr("提交失败，请检查网络或登录状态"));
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

void SubmissionService::submit(const Submission& submission, const QString& problemId,
                               int workspaceId) {
  if (state_ == State::Submitting || state_ == State::Waiting) return;
  lastSubmission_ = submission;
  lastProblemId_ = problemId;
  lastWorkspaceId_ = workspaceId;
  submissionId_.clear();
  pollCount_ = 0;

  setState(State::Submitting);
  submitWatcher_->setFuture(provider_->submit(submission));
}

void SubmissionService::resubmit() {
  if (lastSubmission_.titleSlug.isEmpty()) return;
  submit(lastSubmission_, lastProblemId_, lastWorkspaceId_);
}

void SubmissionService::onPollFinished() {
  const JudgeResult result = pollWatcher_->result();
  if (result.done) {
    finishDone(result);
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

}  // namespace alg
