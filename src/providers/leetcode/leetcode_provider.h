#pragma once

#include <QJsonObject>

#include <functional>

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
  // 分页拉取全部题目：每波 kFetchConcurrency 页并发，whenAll 完成后接下一波，
  // 直至 skip >= total；结果按题号升序去重返回（PRD 8.1 V1.4）。
  // 失败页（totalNum<=0）不并入结果，且对该波失败 offset 重试一次，仍失败则停止（complete=false）。
  QFuture<ProblemListFetchResult> fetchAllProblems() override;
  // V1.9 增量拉取：从 skip 起分页拉满（新增题补拉用）
  QFuture<ProblemListFetchResult> fetchProblemsFrom(int skip) override;
  // V1.9 状态快照：/api/problems/all/ 单请求返回全量做题状态 + slug/标题
  QFuture<ProblemStatusPage> fetchAllProblemStatus() override;
  QFuture<ProblemSummaryResult> fetchProblemSummaries(const QVector<QString>& slugs) override;
  QFuture<ProblemDetail> fetchProblemDetail(const QString& titleSlug) override;
  QFuture<SubmitResponse> submit(const Submission& s) override;
  QFuture<JudgeResult> pollSubmission(const QString& submissionId) override;
  QFuture<Session> validateSession() override;
  void setListProgressCallback(std::function<void(int, int)> cb) override;

 private:
  QFuture<ProblemListFetchResult> startFetchAll(int skip);

  INetworkClient* client_ = nullptr;
  Site site_ = Site::Cn;
  std::function<void(int, int)> listProgressCb_;  // 每波后回调（M8）
};

}  // namespace alg::lc
