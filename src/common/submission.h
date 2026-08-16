#pragma once

#include <QString>

// 提交 / 判题数据结构（TDD 6.2.1 契约：submit / check 接口）。

namespace alg {

// LeetCode 判题状态码（TDD 6.2.1，实测复核后回填）
enum class JudgeStatus : int {
  Accepted = 10,
  WrongAnswer = 11,
  MemoryLimitExceeded = 12,
  RuntimeError = 15,
  CompileError = 20,
  TimeLimitExceeded = 30,
  Unknown = -1,
};

struct Submission {
  QString titleSlug;
  QString questionId;
  QString code;  // typed_code
};

// POST /problems/{slug}/submit/ 的响应
struct SubmitResponse {
  QString submissionId;
  bool ok = false;
  int errorCode = 0;   // err::Code 原值（审计 M4：提交失败分级，区分网络/服务端/业务）
  int httpStatus = 0;  // 服务端错误时的 HTTP 状态码（0 = 无）
};

// GET /submissions/detail/{id}/check/ 的响应（TDD 6.2.1）
struct JudgeResult {
  QString state;       // SUCCESS / 其他
  QString statusMsg;   // Accepted / Wrong Answer / ...
  int statusCode = 0;  // JudgeStatus 原值
  int totalCorrect = 0;
  int totalTestcases = 0;
  QString statusRuntime;  // "51 ms"
  QString memory;         // "6.2 MB"
  QString codeOutput;     // 首个失败用例期望输出
  QString codeAnswer;     // 首个失败用例实际输出
  QString runtimeError;   // 运行时错误信息
  QString compileError;   // 编译错误信息
  bool done = false;      // state == "SUCCESS"
  bool networkError = false;  // 审计 M3：check 请求网络失败（断网 ≠ 判题排队）

  JudgeStatus judgeStatus() const { return static_cast<JudgeStatus>(statusCode); }
};

}  // namespace alg
