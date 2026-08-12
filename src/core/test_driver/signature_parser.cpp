#include "core/test_driver/signature_parser.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

namespace alg::test_driver {

namespace {

QString safeString(const QJsonObject& o, const char* key) {
  return o.value(QLatin1String(key)).toString();
}

}  // namespace

ProblemSignature SignatureParser::parse(const QString& metaDataJson) {
  ProblemSignature sig;
  if (metaDataJson.isEmpty()) return sig;

  QJsonParseError parseError;
  const QJsonDocument doc = QJsonDocument::fromJson(metaDataJson.toUtf8(), &parseError);
  if (parseError.error != QJsonParseError::NoError || !doc.isObject()) return sig;
  const QJsonObject root = doc.object();

  // 设计题：metaData 携带 classname / constructor / methods（TDD 6.4.6）。
  sig.isDesignClass =
      root.contains("classname") || root.contains("constructor") || root.contains("methods");
  if (sig.isDesignClass) {
    sig.className = safeString(root, "classname");
    sig.valid = true;  // valid 但标记设计类，由生成器转 Manual Mode
    return sig;
  }

  sig.className = safeString(root, "classname");
  if (sig.className.isEmpty()) sig.className = QStringLiteral("Solution");
  sig.methodName = safeString(root, "name");

  const QJsonArray params = root.value("params").toArray();
  sig.params.reserve(params.size());
  for (const auto& value : params) {
    const QJsonObject o = value.toObject();
    LeetCodeTypeSpec spec;
    spec.name = safeString(o, "name");
    spec.type = safeString(o, "type");
    if (spec.name.isEmpty() || spec.type.isEmpty()) return ProblemSignature{};
    sig.params.push_back(std::move(spec));
  }
  sig.returnType = safeString(root.value("return").toObject(), "type");

  if (sig.methodName.isEmpty() || sig.params.isEmpty() || sig.returnType.isEmpty())
    return ProblemSignature{};
  sig.valid = true;
  return sig;
}

}  // namespace alg::test_driver
