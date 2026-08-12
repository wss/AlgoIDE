#pragma once

#include <QFrame>

class QLabel;
class QPushButton;

namespace alg {

// 错误横幅（TDD 7.1 / 6.10）：网络/会话错误提示 + 立即重试。
// 平时隐藏，showError 时显示；重试按钮经 retryRequested 交给 Application。
class ErrorBanner : public QFrame {
  Q_OBJECT

 public:
  explicit ErrorBanner(QWidget* parent = nullptr);

  void showError(const QString& message);

 signals:
  void retryRequested();

 private:
  QLabel* messageLabel_ = nullptr;
  QPushButton* retryButton_ = nullptr;
};

}  // namespace alg
