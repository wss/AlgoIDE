#pragma once

#include <QWidget>

class QLabel;
class QPushButton;

namespace alg {

struct ToolchainInfo;

// 工具链遮罩（TDD 6.10）：Toolchain Missing/Broken 时覆盖主窗口提示。
class ToolchainOverlay : public QWidget {
  Q_OBJECT

 public:
  explicit ToolchainOverlay(QWidget* parent = nullptr);

  void showToolchain(const ToolchainInfo& info);

 signals:
  void retryRequested();
  void pathSelected(const QString& gxxPath);

 protected:
  void resizeEvent(QResizeEvent* event) override;

 private:
  QLabel* messageLabel_ = nullptr;
  QPushButton* retryButton_ = nullptr;
  QPushButton* chooseButton_ = nullptr;
};

}  // namespace alg
