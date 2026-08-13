#include <gtest/gtest.h>

#include "core/test_driver/test_driver_generator.h"

namespace {

using alg::test_driver::TestDriverGenerator;

}  // namespace

TEST(TestDriverGeneratorTest, GeneratesAutoDriverForTwoSum) {
  const QString meta = R"({"name":"twoSum","params":[{"name":"nums","type":"integer[]"},)"
                       R"({"name":"target","type":"integer"}],"return":{"type":"integer[]"}})";
  const auto driver = TestDriverGenerator::generateFromMetadata(meta);
  ASSERT_EQ(driver.mode, "auto");
  EXPECT_TRUE(driver.source.contains("lc::CaseReader cases(\"tests\", paramNames)"));
  EXPECT_TRUE(driver.source.contains("lc::parse<std::vector<int>>(c.value(\"nums\"))"));
  EXPECT_TRUE(driver.source.contains("auto result = s.twoSum(nums, target);"));
  EXPECT_TRUE(driver.source.contains("lc::print(result);"));
  EXPECT_TRUE(driver.source.contains("\"---CASE \" << idx"));
  // TDD 6.4.2 双模式：默认批量扫描 tests/*.in；--case 从 stdin 读单组输入
  EXPECT_TRUE(driver.source.contains("argv[1]) == \"--case\""));
  EXPECT_TRUE(driver.source.contains("lc::CaseReader::readFromStream(std::cin, paramNames)"));
}

TEST(TestDriverGeneratorTest, VoidReturnSkipsPrint) {
  const QString meta = R"({"name":"hello","params":[{"name":"n","type":"integer"}],)"
                       R"("return":{"type":"void"}})";
  const auto driver = TestDriverGenerator::generateFromMetadata(meta);
  ASSERT_EQ(driver.mode, "auto");
  EXPECT_TRUE(driver.source.contains("s.hello(n);"));
  EXPECT_FALSE(driver.source.contains("lc::print"));
  EXPECT_TRUE(driver.source.contains("\"---CASE \" << idx"));
}

TEST(TestDriverGeneratorTest, UnsupportedTypeFallsBackToManual) {
  const QString meta = R"({"name":"f","params":[{"name":"x","type":"custom"}],)"
                       R"("return":{"type":"integer"}})";
  const auto driver = TestDriverGenerator::generateFromMetadata(meta);
  EXPECT_EQ(driver.mode, "manual");
  EXPECT_FALSE(driver.error.isEmpty());
  EXPECT_TRUE(driver.source.contains("TODO"));
}

TEST(TestDriverGeneratorTest, DesignClassFallsBackToManual) {
  const QString meta = R"({"classname":"LRUCache","constructor":{"params":[]},)"
                       R"("methods":[{"name":"get","params":[],"return":{"type":"integer"}}]})";
  const auto driver = TestDriverGenerator::generateFromMetadata(meta);
  EXPECT_EQ(driver.mode, "manual");
  EXPECT_TRUE(driver.error.contains("设计题"));
}

TEST(TestDriverGeneratorTest, InvalidMetadataFallsBackToManual) {
  const auto driver = TestDriverGenerator::generateFromMetadata(QString());
  EXPECT_EQ(driver.mode, "manual");
  EXPECT_TRUE(driver.error.contains("解析失败"));
}
