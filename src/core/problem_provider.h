#pragma once

#include <QFuture>

#include "common/problem.h"
#include "common/session.h"
#include "common/submission.h"

// Provider 接口（TDD 6.2，Core 层定义；实现放在 providers/）。
// 全部异步返回 QFuture；提交/判题依赖会话 Cookie，未登录时由 SessionManager
// 在业务层拦截（见 6.1）。

namespace alg {

class IProblemProvider {
 public:
  virtual ~IProblemProvider() = default;

  virtual QFuture<ProblemListPage> fetchProblems(const ProblemQuery& q) = 0;
  virtual QFuture<ProblemDetail> fetchProblemDetail(const QString& titleSlug) = 0;
  virtual QFuture<SubmitResponse> submit(const Submission& s) = 0;
  virtual QFuture<JudgeResult> pollSubmission(const QString& submissionId) = 0;
  // 登录态校验（TDD 6.1）：使用当前注入的 Cookie 调 userStatus。
  virtual QFuture<Session> validateSession() = 0;
};

}  // namespace alg
