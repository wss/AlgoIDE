#pragma once

#include <QString>

// 本地测试用例（PRD 8.5 / TDD 6.4.1 / 8.2）。
// 权威存储是 workspace/tests/ 下的 case_NNN.{in,out,meta.json} 文件；
// test_case 表仅作 UI 索引（TDD 8.2 说明）。

namespace alg {

struct TestCase {
  QString file;             // "case_001"（不含扩展名）
  QString input;
  QString expectedOutput;
  bool enabled = true;
  QString source;           // sample（题目自带）/ custom（用户自定义）
};

}  // namespace alg
