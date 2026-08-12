#include <gtest/gtest.h>

#include "core/test_driver/signature_parser.h"

namespace {

using alg::test_driver::SignatureParser;

}  // namespace

TEST(SignatureParserTest, ParsesTwoSumMetadata) {
  const QString meta = R"({"name":"twoSum","params":[{"name":"nums","type":"integer[]"},)"
                       R"({"name":"target","type":"integer"}],"return":{"type":"integer[]"}})";
  const auto sig = SignatureParser::parse(meta);
  ASSERT_TRUE(sig.valid);
  EXPECT_EQ(sig.className, "Solution");
  EXPECT_EQ(sig.methodName, "twoSum");
  ASSERT_EQ(sig.params.size(), 2);
  EXPECT_EQ(sig.params.at(0).name, "nums");
  EXPECT_EQ(sig.params.at(0).type, "integer[]");
  EXPECT_EQ(sig.params.at(1).type, "integer");
  EXPECT_EQ(sig.returnType, "integer[]");
  EXPECT_FALSE(sig.isDesignClass);
}

TEST(SignatureParserTest, MarksDesignClass) {
  const QString meta = R"({"classname":"LRUCache","constructor":{"params":[{"name":"capacity",)"
                       R"("type":"integer"}]},"methods":[{"name":"get","params":[],)"
                       R"("return":{"type":"integer"}}]})";
  const auto sig = SignatureParser::parse(meta);
  EXPECT_TRUE(sig.valid);
  EXPECT_TRUE(sig.isDesignClass);
  EXPECT_EQ(sig.className, "LRUCache");
}

TEST(SignatureParserTest, InvalidMetadataReturnsInvalid) {
  EXPECT_FALSE(SignatureParser::parse(QString()).valid);
  EXPECT_FALSE(SignatureParser::parse(QStringLiteral("not json")).valid);
  EXPECT_FALSE(SignatureParser::parse(QStringLiteral("{}")).valid);
  const QString missingReturn = R"({"name":"f","params":[{"name":"x","type":"integer"}]})";
  EXPECT_FALSE(SignatureParser::parse(missingReturn).valid);
}
