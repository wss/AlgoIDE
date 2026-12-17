#pragma once

#include <QFuture>

#include <functional>

#include "common/problem.h"
#include "common/session.h"
#include "common/submission.h"

// Provider 接口（TDD 6.2，Core 层定义；实现放在 providers/）。
// 全部异步返回 QFuture；提交/判题依赖会话 Cookie，未登录时由 SessionManager
// 在业务层拦截（见 6.1）。

namespace alg {

// 全量分页拉取结果：complete=false 表示中途失败（部分页拉取失败），problems 为已拉到的部分结果。
struct ProblemListFetchResult {
  QVector<Problem> problems;
  bool complete = false;
};

// 列表级摘要批量结果：局部失败不能抹掉 REST 已提供的标题、难度和会员标记。
// retryableFailure 仅在传输错误或服务端临时错误时置位，供服务层合并提示一次。
struct ProblemSummaryResult {
  QVector<Problem> problems;
  QVector<QString> failedSlugs;
  bool attempted = false;
  bool retryableFailure = false;
};

class IProblemProvider {
 public:
  virtual ~IProblemProvider() = default;

  virtual QFuture<ProblemListPage> fetchProblems(const ProblemQuery& q) = 0;
  // 分页拉取全部题目（PRD 8.1 V1.4：免费用户可见题目全量，当前约 4400 题）。
  // 默认实现退化为单页（不覆盖的 Provider/测试 Fake 保持旧行为）；
  // complete 按单页 totalNum>0 视为"拉满"。
  virtual QFuture<ProblemListFetchResult> fetchAllProblems() {
    return fetchProblems(ProblemQuery{})
        .then([](const ProblemListPage& page) {
          ProblemListFetchResult r;
          r.problems = page.problems;
          r.complete = page.totalNum > 0;
          return r;
        });
  }
  // 拉取进度回调（M8）：每波完成后调用 (已拉取数, total；total 未知为 -1)。
  // 默认空实现，供不关心进度的 Provider/测试 Fake 忽略。
  virtual void setListProgressCallback(std::function<void(int, int)> cb) {}

  // V1.9 快路径：从 skip 起分页拉满（新题过多时的全量兜底仍走 fetchAllProblems；
  // 本方法保留给测试 / 兼容，日常刷新不再按 skip 续翻）。
  virtual QFuture<ProblemListFetchResult> fetchProblemsFrom(int skip) {
    Q_UNUSED(skip);
    return fetchAllProblems();
  }
  // V1.9 状态快照：单请求返回全量做题状态（/api/problems/all/）。
  // 用 titleSlug 与本地缓存差分检测新题；ok=false 表示请求失败/不可用。
  virtual QFuture<ProblemStatusPage> fetchAllProblemStatus() {
    QPromise<ProblemStatusPage> promise;
    promise.addResult({});
    promise.finish();
    return promise.future();
  }
  // V1.9：按 slug 拉列表级摘要（中文标题 + 标签），不含题面 HTML。
  // 默认空实现；新题补全时调用，失败则保留 REST 英文标题。
  virtual QFuture<ProblemSummaryResult> fetchProblemSummaries(const QVector<QString>& slugs) {
    Q_UNUSED(slugs);
    QPromise<ProblemSummaryResult> promise;
    promise.addResult({});
    promise.finish();
    return promise.future();
  }

  virtual QFuture<ProblemDetail> fetchProblemDetail(const QString& titleSlug) = 0;
  virtual QFuture<SubmitResponse> submit(const Submission& s) = 0;
  virtual QFuture<JudgeResult> pollSubmission(const QString& submissionId) = 0;
  // 登录态校验（TDD 6.1）：使用当前注入的 Cookie 调 userStatus。
  virtual QFuture<Session> validateSession() = 0;
};

}  // namespace alg
