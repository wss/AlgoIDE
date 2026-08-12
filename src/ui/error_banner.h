#pragma once

#include <QFrame>

class QEvent;
class QGraphicsOpacityEffect;
class QLabel;
class QPropertyAnimation;
class QPushButton;
class QTimer;

namespace alg {

// 顶部居中气泡提示：短暂展示后渐隐；可选「立即重试」。
class ErrorBanner : public QFrame {
  Q_OBJECT

 public:
  explicit ErrorBanner(QWidget* parent = nullptr);

  // 普通提示（默认约 2.6s 后渐隐，无重试按钮）
  void showToast(const QString& message, int durationMs = 2600);
  // 可重试错误（展示重试按钮；更长停留，仍可手动关闭）
  void showError(const QString& message, int durationMs = 8000);

 signals:
  void retryRequested();

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  void present(const QString& message, bool withRetry, int durationMs);
  void reposition();
  void startFadeOut();

  QLabel* messageLabel_ = nullptr;
  QPushButton* retryButton_ = nullptr;
  QGraphicsOpacityEffect* opacity_ = nullptr;
  QPropertyAnimation* fade_ = nullptr;
  QTimer* hideTimer_ = nullptr;
};

}  // namespace alg
