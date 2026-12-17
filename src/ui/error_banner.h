#pragma once

#include "ui/smooth_widgets.h"

class QEvent;
class QGraphicsOpacityEffect;
class QLabel;
class QPropertyAnimation;
class QTimer;

namespace alg {

// 顶部居中气泡提示：短暂展示后渐隐（纯文案，无重试按钮）。
class ErrorBanner : public SmoothFrame {
  Q_OBJECT

 public:
  explicit ErrorBanner(QWidget* parent = nullptr);

  // 普通提示（默认约 2.6s 后渐隐）
  void showToast(const QString& message, int durationMs = 2600);
  // 兼容旧调用：等同 showToast（网络重试已迁至账号下拉）
  void showError(const QString& message, int durationMs = 2600);

  // 主题切换后刷新气泡配色（避免白色主题下文字/边框对比度错误）
  void refreshTheme();

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  void present(const QString& message, int durationMs);
  void reposition();
  void startFadeOut();

  QLabel* iconLabel_ = nullptr;
  QLabel* messageLabel_ = nullptr;
  QGraphicsOpacityEffect* opacity_ = nullptr;
  QPropertyAnimation* fade_ = nullptr;
  QTimer* hideTimer_ = nullptr;
};

}  // namespace alg
