#pragma once

#include <QByteArray>
#include <QString>

// 会话领域对象（TDD 6.1 / 6.12.1）。rawCookie 由 SessionManager 加密落库。

namespace alg {

struct Session {
  QString username;      // userStatus 校验后的用户名（可空 = 未回填）
  QByteArray rawCookie;  // "k=v; k2=v2" 原文，仅内存持有
  bool valid = false;
};

}  // namespace alg
