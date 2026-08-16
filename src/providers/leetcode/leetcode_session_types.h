#pragma once

#include <QMetaType>
#include <QString>

#include "common/error_codes.h"

// WebEngine 登录 PoC 的会话状态与认证结果类型（TDD 6.1.2）。
// LoginState 由 SessionManager 维护；AuthResult 由 LeetCodeClient 产出。

namespace alg::lc {

enum class LoginState {
  NotLoggedIn,     // 未登录
  LoggingIn,       // 登录中（WebEngine 已打开，等待用户完成网页登录）
  LoggedIn,        // 已登录（Cookie + userStatus 双重确认）
  SessionExpired,  // 会话失效
  NetworkError,    // 网络错误
};

struct AuthResult {
  bool signedIn = false;                // userStatus.isSignedIn
  QString username;                     // 展示名：资料 realName 优先
  QString userSlug;                     // 主页 /u/{slug}/
  QString avatarUrl;                    // 头像 URL，可空
  err::Code errorCode = err::Code::Ok;  // Ok = 请求成功解析；非 Ok 见 error_codes.h
  int httpStatus = 0;                   // 0 = 未收到 HTTP 响应
};

}  // namespace alg::lc

Q_DECLARE_METATYPE(alg::lc::LoginState)
