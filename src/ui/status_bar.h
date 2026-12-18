#pragma once

#include <QStatusBar>

class QLabel;

namespace alg {

// 原生状态栏：纯文本无需为首个 QML 场景初始化 Quick 渲染栈。
class StatusBar : public QStatusBar {
  Q_OBJECT

 public:
  explicit StatusBar(QWidget* parent = nullptr);
  ~StatusBar() override = default;

  void setCursorPosition(int line, int column);
  void setLanguageStandard(const QString& standard);
  void setSessionStatus(const QString& username);
  void setToolchainStatus(const QString& text);
  void setToolchainName(const QString& name);
  void setBusy(bool busy);
  void setNetworkStatus(const QString& text);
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
