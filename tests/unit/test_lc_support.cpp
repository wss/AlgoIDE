#include <functional>
#include <sstream>

#include <gtest/gtest.h>

#include "resources/lc_support.h"

namespace {

std::string capturePrint(std::function<void()> fn) {
  std::ostringstream buffer;
  auto* old = std::cout.rdbuf(buffer.rdbuf());
  fn();
  std::cout.rdbuf(old);
  return buffer.str();
}

}  // namespace

TEST(LcSupportTest, ParsesScalars) {
  EXPECT_EQ(lc::parse<int>(" 42 "), 42);
  EXPECT_EQ(lc::parse<long long>("-7"), -7LL);
  EXPECT_DOUBLE_EQ(lc::parse<double>("3.14"), 3.14);
  EXPECT_TRUE(lc::parse<bool>("true"));
  EXPECT_FALSE(lc::parse<bool>("false"));
  EXPECT_EQ(lc::parse<std::string>("\"abc\\n\""), "abc\n");
}

TEST(LcSupportTest, ParsesVectorsAndNested) {
  const auto v = lc::parse<std::vector<int>>("[2,7,11,15]");
  ASSERT_EQ(v.size(), 4);
  EXPECT_EQ(v.at(1), 7);

  const auto strings = lc::parse<std::vector<std::string>>("[\"a\",\"b\"]");
  ASSERT_EQ(strings.size(), 2);
  EXPECT_EQ(strings.at(1), "b");

  const auto nested = lc::parse<std::vector<std::vector<int>>>("[[1,2],[3]]");
  ASSERT_EQ(nested.size(), 2);
  ASSERT_EQ(nested.at(1).size(), 1);
  EXPECT_EQ(nested.at(1).at(0), 3);

  EXPECT_TRUE(lc::parse<std::vector<int>>("[]").empty());
}

TEST(LcSupportTest, ParsesAndPrintsListNode) {
  lc::ListNode* head = lc::parse<lc::ListNode*>("[1,2,3]");
  ASSERT_NE(head, nullptr);
  EXPECT_EQ(head->val, 1);
  ASSERT_NE(head->next, nullptr);
  EXPECT_EQ(head->next->val, 2);
  EXPECT_EQ(capturePrint([head] { lc::print(head); }), "[1,2,3]");
  EXPECT_EQ(capturePrint([] { lc::print(static_cast<lc::ListNode*>(nullptr)); }), "[]");
}

TEST(LcSupportTest, ParsesAndPrintsTreeNode) {
  lc::TreeNode* root = lc::parse<lc::TreeNode*>("[3,9,20,null,null,15,7]");
  ASSERT_NE(root, nullptr);
  EXPECT_EQ(root->val, 3);
  ASSERT_NE(root->right, nullptr);
  EXPECT_EQ(root->right->val, 20);
  EXPECT_EQ(capturePrint([root] { lc::print(root); }), "[3,9,20,null,null,15,7]");
}

TEST(LcSupportTest, PrintsFormattedValues) {
  EXPECT_EQ(capturePrint([] { lc::print(std::vector<int>{0, 1}); }), "[0,1]");
  EXPECT_EQ(capturePrint([] { lc::print(std::string("ab")); }), "\"ab\"");
  EXPECT_EQ(capturePrint([] { lc::print(true); }), "true");
  EXPECT_EQ(capturePrint([] { lc::print(false); }), "false");
  EXPECT_EQ(capturePrint([] { lc::print(std::vector<std::string>{"a", "b"}); }), "[\"a\",\"b\"]");
}

TEST(LcSupportTest, ReadFromStreamParsesNamedAndPositional) {
  // --case 单用例模式：参数名 = 值（TDD 6.4.2）
  std::istringstream named("nums = [2,7,11,15]\ntarget = 9\n");
  const auto c1 = lc::CaseReader::readFromStream(named, {"nums", "target"});
  EXPECT_EQ(lc::parse<std::vector<int>>(c1.value("nums")).size(), 4u);
  EXPECT_EQ(lc::parse<int>(c1.value("target")), 9);

  // 位置模式：无 "=" 的行按签名顺序取值
  std::istringstream positional("[1,2]\n3\n");
  const auto c2 = lc::CaseReader::readFromStream(positional, {"nums", "target"});
  EXPECT_EQ(lc::parse<int>(c2.value("target")), 3);
  EXPECT_THROW(c2.value("missing"), std::runtime_error);

  // 空输入 → 空 Case，取值抛错（驱动层转为明确错误 + 非零退出）
  std::istringstream empty("");
  const auto c3 = lc::CaseReader::readFromStream(empty, {"nums"});
  EXPECT_THROW(c3.value("nums"), std::runtime_error);
}
