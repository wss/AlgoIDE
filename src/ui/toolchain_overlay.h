#pragma once

#include <QWidget>

class QFrame;
class QLabel;
class QPushButton;

namespace alg {

struct ToolchainInfo;

// 工具链遮罩（TDD 6.10 / 瑞士规格 6.3）：Toolchain Missing/Broken 时覆盖主窗口提示。
// 展示错误码 + 简述；主按钮「重新检测」= solid，次按钮「打开诊断日志」/「手动选择」= 描边。
class ToolchainOverlay : public QWidget {
  Q_OBJECT

  public:
  explicit ToolchainOverlay(QWidget* parent = nullptr);

  void showToolchain(const ToolchainInfo& info);
  // 主题切换：重设内联固化过的颜色（M16）
  void refreshTheme();

  signals:
  void retryRequested();
  void pathSelected(const QString& gxxPath);
  void openDiagnosticsRequested();

  protected:
  void resizeEvent(QResizeEvent* event) override;

  private:
  void applyStyles();

  QWidget* dim_ = nullptr;
  QFrame* card_ = nullptr;
  QLabel* titleLabel_ = nullptr;
  QLabel* messageLabel_ = nullptr;
  QLabel* errorCodeLabel_ = nullptr;
  QPushButton* retryButton_ = nullptr;
  QPushButton* chooseButton_ = nullptr;
  QPushButton* diagnosticsButton_ = nullptr;
};

}  // namespace alg
