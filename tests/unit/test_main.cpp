#include <QApplication>

#include <gtest/gtest.h>

// M0 冒烟测试：验证测试框架可运行。
TEST(Smoke, Sanity) {
  EXPECT_EQ(2 + 2, 4);
}

// 测试可执行入口：创建 QApplication 以支撑 Qt 事件循环（信号/QFutureWatcher）。
int main(int argc, char* argv[]) {
  QApplication app(argc, argv);
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
