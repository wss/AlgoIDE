#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace alg::test_driver {

// 题目参数类型（TDD 6.4.3）
struct LeetCodeTypeSpec {
  QString name;
  QString type;  // integer / integer[] / string / listnode / treenode ...
};

// 题目签名（TDD 6.4.3）：由 LeetCode metaData 解析，驱动生成器按它拼装代码。
struct ProblemSignature {
  QString className = QStringLiteral("Solution");
  QString methodName;
  QVector<LeetCodeTypeSpec> params;
  QString returnType;
  bool isDesignClass = false;  // 多方法类（LRUCache 等），V0.1 不支持
  bool valid = false;
};

// metaData JSON → ProblemSignature（TDD 6.4.3）。
// 解析失败 / 字段缺失返回 valid=false，不抛异常。
class SignatureParser {
 public:
  static ProblemSignature parse(const QString& metaDataJson);
};

}  // namespace alg::test_driver
