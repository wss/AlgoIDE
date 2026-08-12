#pragma once

#include <QString>

#include "core/test_driver/signature_parser.h"

namespace alg::test_driver {

// 生成结果（TDD 6.4.2 / 6.4.5）：
// mode=auto 时 source 为可直接编译的 main.cpp；mode=manual 时为可编辑占位。
struct GeneratedDriver {
  QString source;
  QString mode;   // auto / manual
  QString error;  // manual 时的原因
};

// 测试驱动生成器（TDD 6.4.2）：按 ProblemSignature 拼装代码片段，
// 不整文件模板；类型不支持 / 设计题 / 签名无效时回退 Manual Mode。
class TestDriverGenerator {
 public:
  static GeneratedDriver generate(const ProblemSignature& signature);
  static GeneratedDriver generateFromMetadata(const QString& metaDataJson);

 private:
  static GeneratedDriver manual(const QString& reason);
};

}  // namespace alg::test_driver
