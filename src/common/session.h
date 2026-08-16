#pragma once

#include <QString>

// 会话领域对象（TDD 6.1 / 6.12.1）。Cookie 由 SessionManager 持有并经
// LeetCodeSessionStore 加密落库，本结构体只承载校验结果（审计 C#14：删除
// 冗余 rawCookie 字段）。

namespace alg {

struct Session {
  QString username;  // 展示名（realName 优先；可空 = 未回填）
  bool valid = false;
  int errorCode = 0;  // err::Code 原值；0 = Ok（离线/校验失败时区分原因）
};

}  // namespace alg
