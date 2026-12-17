#pragma once

#include <QJsonDocument>
#include <QJsonObject>

#include "common/problem.h"
#include "common/session.h"
#include "common/submission.h"

// LeetCode 响应 DTO 与容错解析（TDD 6.2.1 契约 / 6.2.2）。
// 字段一律可选，缺失或类型不符时给默认值，不抛异常；接口变化只改本文件。
// 解析入口：graphql 响应取 obj["data"][op]，再逐项提取。

namespace alg::lc {

struct UserStatusDto {
  bool isSignedIn = false;
  QString username;
  QString realName;  // cn 站昵称（网页顶栏展示名）；空则回退 username
  QString userSlug;
  QString avatar;  // 头像 URL，可空

  // UI 展示名：realName → username → userSlug（均 trim；全空则空串）。
  QString displayName() const;
};

// 公开资料（补昵称/头像）：data.userProfilePublicProfile.profile 或 data.matchedUser.profile
struct UserPublicProfileDto {
  QString realName;
  QString avatar;
  QString userSlug;
};

// 题目列表：data.problemsetQuestionList
ProblemListPage parseProblemList(const QJsonObject& data);
// 题目详情：data.question
ProblemDetail parseQuestionDetail(const QJsonObject& data);
// 登录态：data.userStatus
UserStatusDto parseUserStatus(const QJsonObject& data);
UserPublicProfileDto parseUserPublicProfile(const QJsonObject& data);
// 提交响应：{ submission_id }
SubmitResponse parseSubmitResponse(const QJsonObject& obj);
// 判题响应：{ state, status_msg, status_code, ... }
JudgeResult parseJudgeResult(const QJsonObject& obj);
// V1.9：/api/problems/all/ 状态快照（{ num_total, stat_status_pairs[] }）。
// status 映射："ac"→AC、"notac"→TRIED、null/其他→空；另解析 slug/英文标题/难度。
// question__hide=true 的条目丢弃；响应不可解析时 ok=false。
ProblemStatusPage parseStatusPage(const QJsonDocument& doc);
// 轻量题条目：data.question（新题补中文标题/标签，不含题面 HTML）。
Problem parseQuestionSummary(const QJsonObject& data);

// 工具：从 GraphQL 响应取 data 段（容错：data 缺失时返回空对象）
QJsonObject graphqlData(const QJsonObject& root);
// 仅提取 GraphQL errors.message；不回传请求、Cookie 或题面正文，供脱敏诊断日志使用。
QString graphqlErrorSummary(const QJsonObject& root);

}  // namespace alg::lc
