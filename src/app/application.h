#pragma once

// 组合根（TDD 6.12.4）：装配全部服务与 UI 的信号连接。
// M0 阶段仅初始化日志并显示主窗口；后续里程碑按依赖顺序逐项加入。
class Application {
 public:
  static int run(int argc, char* argv[]);
};
