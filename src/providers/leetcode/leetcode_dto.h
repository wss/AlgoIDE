#pragma once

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
};

// 题目列表：data.problemsetQuestionList
ProblemListPage parseProblemList(const QJsonObject& data);
// 题目详情：data.question
ProblemDetail parseQuestionDetail(const QJsonObject& data);
// 登录态：data.userStatus
UserStatusDto parseUserStatus(const QJsonObject& data);
// 提交响应：{ submission_id }
SubmitResponse parseSubmitResponse(const QJsonObject& obj);
// 判题响应：{ state, status_msg, status_code, ... }
JudgeResult parseJudgeResult(const QJsonObject& obj);

// 工具：从 GraphQL 响应取 data 段（容错：data 缺失时返回空对象）
QJsonObject graphqlData(const QJsonObject& root);

}  // namespace alg::lc
