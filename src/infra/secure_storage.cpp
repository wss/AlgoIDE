#include "infra/secure_storage.h"

#ifdef Q_OS_WIN
// wincrypt.h 依赖 windows.h 的类型，顺序不可调换
// clang-format off
#include <windows.h>
#include <wincrypt.h>
// clang-format on
#endif

#include "infra/log_service.h"

namespace alg {

bool SecureStorage::isAvailable() const {
#ifdef Q_OS_WIN
  return true;
#else
  return false;
#endif
}

QByteArray SecureStorage::encrypt(const QByteArray& plain) const {
  if (plain.isEmpty()) return {};
#ifdef Q_OS_WIN
  DATA_BLOB in{static_cast<DWORD>(plain.size()),
               reinterpret_cast<BYTE*>(const_cast<char*>(plain.constData()))};
  DATA_BLOB out{};
  if (!CryptProtectData(&in, L"AlgoIDE Session", nullptr, nullptr, nullptr,
                        CRYPTPROTECT_UI_FORBIDDEN, &out)) {
    LOG_ERROR("CryptProtectData failed: {}", static_cast<int>(GetLastError()));
    return {};
  }
  QByteArray result(reinterpret_cast<const char*>(out.pbData), static_cast<int>(out.cbData));
  LocalFree(out.pbData);
  return result;
#else
  LOG_WARN("SecureStorage: 非 Windows 平台使用明文兜底");
  return plain;
#endif
}

QByteArray SecureStorage::decrypt(const QByteArray& cipher) const {
  if (cipher.isEmpty()) return {};
#ifdef Q_OS_WIN
  DATA_BLOB in{static_cast<DWORD>(cipher.size()),
               reinterpret_cast<BYTE*>(const_cast<char*>(cipher.constData()))};
  DATA_BLOB out{};
  if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN,
                          &out)) {
    LOG_ERROR("CryptUnprotectData failed: {}", static_cast<int>(GetLastError()));
    return {};
  }
  QByteArray result(reinterpret_cast<const char*>(out.pbData), static_cast<int>(out.cbData));
  LocalFree(out.pbData);
  return result;
#else
  return cipher;
#endif
}

}  // namespace alg
