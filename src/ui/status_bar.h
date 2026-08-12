#pragma once

#include <QStatusBar>

class QLabel;

namespace alg {

// 状态栏（TDD 7.1 / 6.12.2 UI 类）：会话状态 + 工具链状态 + 网络状态。
// 三个标签均为常驻右侧（addPermanentWidget），文本短、带 tooltip，避免重叠/截断。
class StatusBar : public QStatusBar {
  Q_OBJECT

 public:
  explicit StatusBar(QWidget* parent = nullptr);

  void setSessionStatus(const QString& username);
  void setToolchainStatus(const QString& text);
  // 空文本 = 隐藏网络标签（网络恢复正常时清空）
  void setNetworkStatus(const QString& text);

 private:
  QLabel* sessionLabel_ = nullptr;
  QLabel* toolchainLabel_ = nullptr;
  QLabel* networkLabel_ = nullptr;
};

}  // namespace alg
