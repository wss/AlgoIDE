#pragma once

#include <QString>

namespace alg {

// 编译错误条目（TDD 6.6）：从 g++ stderr 解析，供错误列表点击定位。
struct CompileErrorItem {
  QString file;
  int line = -1;
  int column = -1;
  QString message;
  QString raw;
};

}  // namespace alg
