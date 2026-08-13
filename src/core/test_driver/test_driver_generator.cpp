#include "core/test_driver/test_driver_generator.h"

#include "core/test_driver/type_codec_spec.h"

namespace alg::test_driver {

namespace {

QString joinParamNames(const QVector<LeetCodeTypeSpec>& params) {
  QStringList names;
  names.reserve(params.size());
  for (const auto& p : params) names << p.name;
  return names.join(QStringLiteral(", "));
}

}  // namespace

GeneratedDriver TestDriverGenerator::generate(const ProblemSignature& signature) {
  if (!signature.valid) return manual(QStringLiteral("metaData 缺失或解析失败"));
  if (signature.isDesignClass) return manual(QStringLiteral("设计题（多方法类）V0.1 暂不支持"));

  const TypeCodecEntry* returnEntry = TypeCodecSpec::lookup(signature.returnType);
  if (!returnEntry && signature.returnType != QStringLiteral("void"))
    return manual(QStringLiteral("返回类型不支持：%1").arg(signature.returnType));
  for (const auto& p : signature.params) {
    if (!TypeCodecSpec::isSupported(p.type))
      return manual(QStringLiteral("参数类型不支持：%1（%2）").arg(p.name, p.type));
  }

  GeneratedDriver out;
  out.mode = QStringLiteral("auto");
  QString code;
  code += QStringLiteral(
      "#include \"lc_support.h\"\n"
      "#include \"solution.cpp\"\n"
      "\n"
      "int main(int argc, char* argv[])\n"
      "{\n"
      "    const std::vector<std::string> paramNames = {");
  for (int i = 0; i < signature.params.size(); ++i) {
    if (i > 0) code += QStringLiteral(", ");
    code += QStringLiteral("\"%1\"").arg(signature.params.at(i).name);
  }
  code += QStringLiteral(
      "};\n"
      "    // 单组用例执行（解析失败输出明确错误并以非零码退出，TDD 6.4.2）\n"
      "    auto runCase = [](const lc::Case& c, int idx) -> bool {\n"
      "        try {\n");
  for (const auto& p : signature.params) {
    const TypeCodecEntry* entry = TypeCodecSpec::lookup(p.type);
    code += QStringLiteral("            auto %1 = lc::parse<%2>(c.value(\"%1\"));\n")
                .arg(p.name, QString::fromUtf8(entry->cppType));
  }
  code += QStringLiteral("            %1 s;\n").arg(signature.className);
  if (signature.returnType == QStringLiteral("void")) {
    code += QStringLiteral("            s.%1(%2);\n")
                .arg(signature.methodName, joinParamNames(signature.params));
    code += QStringLiteral(
        "            std::cout << \"---CASE \" << idx << \"---\\n\";\n");
  } else {
    code += QStringLiteral("            auto result = s.%1(%2);\n")
                .arg(signature.methodName, joinParamNames(signature.params));
    code += QStringLiteral(
        "            std::cout << \"---CASE \" << idx << \"---\\n\";\n"
        "            lc::print(result);\n"
        "            std::cout << \"\\n\";\n");
  }
  code += QStringLiteral(
      "            return true;\n"
      "        } catch (const std::exception& e) {\n"
      "            std::cerr << \"case parse error: \" << e.what() << \"\\n\";\n"
      "            return false;\n"
      "        }\n"
      "    };\n"
      "    // 单用例模式（--case）：从 stdin 读取一组输入（RunnerEngine 管道注入）\n"
      "    if (argc > 1 && std::string(argv[1]) == \"--case\") {\n"
      "        const lc::Case c = lc::CaseReader::readFromStream(std::cin, paramNames);\n"
      "        return runCase(c, 0) ? 0 : 2;\n"
      "    }\n"
      "    // 批量模式（默认）：扫描 tests/*.in 逐组执行\n"
      "    lc::CaseReader cases(\"tests\", paramNames);\n"
      "    int idx = 0;\n"
      "    while (auto c = cases.next()) {\n"
      "        if (!runCase(*c, idx++)) return 2;\n"
      "    }\n"
      "    return 0;\n"
      "}\n");
  out.source = code;
  return out;
}

GeneratedDriver TestDriverGenerator::generateFromMetadata(const QString& metaDataJson) {
  return generate(SignatureParser::parse(metaDataJson));
}

GeneratedDriver TestDriverGenerator::manual(const QString& reason) {
  GeneratedDriver out;
  out.mode = QStringLiteral("manual");
  out.error = reason;
  out.source = QStringLiteral(
      "#include \"lc_support.h\"\n"
      "#include \"solution.cpp\"\n"
      "\n"
      "// TODO: 该题型暂不支持自动生成测试驱动（Manual Mode）。\n"
      "// 请手写 main()：读取 tests/*.in 或 stdin，并输出 ---CASE n--- 标记。\n"
      "int main()\n"
      "{\n"
      "    return 0;\n"
      "}\n");
  return out;
}

}  // namespace alg::test_driver
