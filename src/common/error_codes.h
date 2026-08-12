#pragma once

// 错误码约定：0xE0 前缀为应用错误，低位为模块/类型编号（TDD 6.12.1）。
// 0xE001 ~ 0xE006 为 M1 基础错误，0xE007 ~ 0xE00B 为 WebEngine 登录 PoC 新增。
namespace alg::err {

enum class Code : int {
  Ok = 0,

  // --- 通用 ---
  BadArgument = 0xE001,  // 参数非法
  Unsupported = 0xE002,  // 暂不支持（Manual Mode 等）
  IoFailure = 0xE003,    // 文件/磁盘 IO
  Internal = 0xE004,     // 未预期内部错误

  // --- 网络 / 会话 ---
  Network = 0xE005,         // 网络不可达 / 超时
  SessionExpired = 0xE006,  // 会话失效（401 等）

  // --- WebEngine 登录 PoC（TDD 6.1.2） ---
  LoginNotCompleted = 0xE007,     // 网页登录尚未完成 / 无会话 Cookie
  AuthenticationFailed = 0xE008,  // 携带 Cookie 但服务端未认证（isSignedIn=false / 403）
  LeetCodeUnavailable = 0xE009,   // LeetCode 不可用（429 / 5xx / Cloudflare 风控）
  InvalidResponse = 0xE00A,       // 响应非预期（JSON 解析失败 / 缺字段）
  CookieError = 0xE00B,           // Cookie 转换 / 注入异常
};

}  // namespace alg::err
