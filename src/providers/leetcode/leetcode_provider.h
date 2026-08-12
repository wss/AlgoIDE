#pragma once

#include <QJsonObject>

#include "core/problem_provider.h"
#include "infra/network_client.h"
#include "providers/leetcode/leetcode_api_spec.h"

// LeetCode Provider（TDD 6.2.2 分层：api_spec 常量 → DTO 解析 → 本类业务流程）。
// 职责：构造 GraphQL 请求体 → 调 NetworkClient → 用 DTO 解析响应。
// 容错：响应缺失/解析失败返回空结果，不抛异常（错误详情记日志）。

namespace alg::lc {

class LeetCodeProvider : public IProblemProvider {
 public:
  LeetCodeProvider(INetworkClient* client, Site site);

  QFuture<ProblemListPage> fetchProblems(const ProblemQuery& q) override;
  QFuture<ProblemDetail> fetchProblemDetail(const QString& titleSlug) override;
  QFuture<SubmitResponse> submit(const Submission& s) override;
  QFuture<JudgeResult> pollSubmission(const QString& submissionId) override;
  QFuture<Session> validateSession() override;

 private:
  INetworkClient* client_ = nullptr;
  Site site_ = Site::Cn;
};

}  // namespace alg::lc
