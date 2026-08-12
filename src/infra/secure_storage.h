#pragma once

#include <QByteArray>

namespace alg {

// 安全存储（TDD 6.1）：Session/Cookie 使用 Windows DPAPI（CryptProtectData，
// CurrentUser）加密。非 Windows 平台仅为开发兜底（明文 + 警告日志），
// 正式支持目标为 Windows。
class SecureStorage {
 public:
  QByteArray encrypt(const QByteArray& plain) const;
  QByteArray decrypt(const QByteArray& cipher) const;
  bool isAvailable() const;
};

}  // namespace alg
