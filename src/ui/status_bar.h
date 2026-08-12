#pragma once

#include <QStatusBar>

class QLabel;

namespace alg {

// 状态栏（TDD 7.1 / 6.12.2 UI 类）：会话状态 + 工具链状态。
class StatusBar : public QStatusBar {
  Q_OBJECT

 public:
  explicit StatusBar(QWidget* parent = nullptr);

  void setSessionStatus(const QString& username);
  void setToolchainStatus(const QString& text);

 private:
  QLabel* sessionLabel_ = nullptr;
  QLabel* toolchainLabel_ = nullptr;
};

}  // namespace alg
