#pragma once

#include <QString>
#include <QStringList>

namespace alg::test_driver {

// 类型注册表条目（TDD 6.4.4）：LeetCode 类型 ↔ C++ 类型。
// parse/print 表达式由 TestDriverGenerator 按条目拼装。
struct TypeCodecEntry {
  const char* lcType;
  const char* cppType;
};

// LeetCode 类型 ↔ C++ 类型注册表（V0.1，TDD 6.4.4）。
// 扩展方式：lc_support.h 增加 parse/print 实现 + 本表登记一行。
class TypeCodecSpec {
 public:
  static const TypeCodecEntry* lookup(const QString& lcType);
  static bool isSupported(const QString& lcType);
  static QStringList supportedTypes();
};

}  // namespace alg::test_driver
