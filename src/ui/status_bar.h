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
  // 工具链名（如 "MinGW 13.1.0"；父代理喂值，常驻显示）
  void setToolchainName(const QString& name);
  // 忙时 Ready 绿点变琥珀并显示「运行中…」（编译/运行/提交期间）
  void setBusy(bool busy);
  // 空文本 = 隐藏网络标签（网络恢复正常时清空）
  void setNetworkStatus(const QString& text);
  // 主题切换：重新取回内联样式固化过的颜色（M16）
  void refreshTheme();

 private:
  void applyColors();
  void updateStatusIndicator();

  QLabel* statusLabel_ = nullptr;
  QLabel* cursorLabel_ = nullptr;
  QLabel* standardLabel_ = nullptr;
  QLabel* encodingLabel_ = nullptr;
  QLabel* sessionLabel_ = nullptr;
  QLabel* toolchainLabel_ = nullptr;
  QLabel* networkLabel_ = nullptr;
  bool busy_ = false;
};

}  // namespace alg
