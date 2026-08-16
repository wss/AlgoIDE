#pragma once

#include <QString>

// 错误码约定：0xE0 前缀为应用错误，低位为模块/类型编号（TDD 6.12.1 / 16 附录）。
// 0xE001 ~ 0xE006 为 M1 基础错误，0xE007 ~ 0xE00B 为 WebEngine 登录 PoC 新增，
// 0xE00C 为 V1.8 审计修复新增（HTTP 4xx/5xx 与传输类网络错误区分，PRD 25.5）。
// 统一文案目录 errorText()（审计 M11）：UI 提示优先取自该目录，覆盖全量错误码。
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
  SessionExpired = 0xE006,  // 会话失效（401/403）

  // --- WebEngine 登录 PoC（TDD 6.1.2） ---
  LoginNotCompleted = 0xE007,     // 网页登录尚未完成 / 无会话 Cookie
  AuthenticationFailed = 0xE008,  // 携带 Cookie 但服务端未认证（isSignedIn=false）
  LeetCodeUnavailable = 0xE009,   // LeetCode 不可用（429 / 5xx / Cloudflare 风控）
  InvalidResponse = 0xE00A,       // 响应非预期（JSON 解析失败 / 缺字段）
  CookieError = 0xE00B,           // Cookie 转换 / 注入异常

  // --- V1.8 审计修复 ---
  ServerError = 0xE00C,  // HTTP 4xx/5xx 服务端错误（与传输类 Network 区分）
};

// 统一错误文案（TDD 16 / 审计 M11）：全量映射，未知码回退 Internal 文案。
inline QString errorText(int code) {
  switch (static_cast<Code>(code)) {
    case Code::Ok:
      return QStringLiteral("正常");
    case Code::BadArgument:
      return QStringLiteral("参数非法（0xE001）");
    case Code::Unsupported:
      return QStringLiteral("该功能暂不支持（0xE002）");
    case Code::IoFailure:
      return QStringLiteral("文件读写失败，请检查磁盘与权限（0xE003）");
    case Code::Internal:
      return QStringLiteral("发生未预期的内部错误（0xE004），详情见日志");
    case Code::Network:
      return QStringLiteral("网络连接已中断（0xE005），请检查网络后重试");
    case Code::SessionExpired:
      return QStringLiteral("登录已过期（0xE006），请重新登录");
    case Code::LoginNotCompleted:
      return QStringLiteral("尚未完成网页登录（0xE007），请在登录页完成登录");
    case Code::AuthenticationFailed:
      return QStringLiteral("登录凭据未通过校验（0xE008），请重新登录");
    case Code::LeetCodeUnavailable:
      return QStringLiteral("题库服务暂时不可用（0xE009），请稍后重试");
    case Code::InvalidResponse:
      return QStringLiteral("服务器响应无法解析（0xE00A），请稍后重试");
    case Code::CookieError:
      return QStringLiteral("登录凭据处理异常（0xE00B），请重新登录");
    case Code::ServerError:
      return QStringLiteral("服务器返回错误（0xE00C），请稍后重试");
  }
  return QStringLiteral("发生未预期的内部错误（0xE004），详情见日志");
}

}  // namespace alg::err
