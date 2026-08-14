#pragma once

#include <QStatusBar>

class QLabel;

namespace alg {

// 状态栏（TDD 7.1 / 6.12.2 UI 类）：左侧光标行列（编辑器）+ 当前标准；
// 右侧会话状态 + 工具链状态 + 网络状态。
// 右侧标签常驻（addPermanentWidget），文本短、带 tooltip，避免重叠/截断。
class StatusBar : public QStatusBar {
  Q_OBJECT

 public:
  explicit StatusBar(QWidget* parent = nullptr);

  // 光标位置（1-based；行/列为 0 表示暂无编辑器内容）
  void setCursorPosition(int line, int column);
  // 当前编译标准（如 "C++17"）
  void setLanguageStandard(const QString& standard);
  void setSessionStatus(const QString& username);
  void setToolchainStatus(const QString& text);
  // 空文本 = 隐藏网络标签（网络恢复正常时清空）
  void setNetworkStatus(const QString& text);

 private:
  QLabel* cursorLabel_ = nullptr;
  QLabel* standardLabel_ = nullptr;
  QLabel* sessionLabel_ = nullptr;
  QLabel* toolchainLabel_ = nullptr;
  QLabel* networkLabel_ = nullptr;
};

}  // namespace alg
