#include "ui/error_banner.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

#include "ui/theme_palette.h"

namespace alg {

ErrorBanner::ErrorBanner(QWidget* parent) : QFrame(parent) {
  setObjectName(QStringLiteral("errorBanner"));
  setStyleSheet(QStringLiteral("#errorBanner { background: %1; border-bottom: 1px solid %2; }")
                    .arg(theme::bg2().name(), theme::hard().name()));
  setMinimumHeight(34);  // 长消息换行时允许撑高，不再固定截断

  auto* layout = new QHBoxLayout(this);
  layout->setContentsMargins(10, 2, 6, 2);
  layout->setSpacing(8);

  auto* icon = new QLabel(QStringLiteral("⚠"), this);
  icon->setStyleSheet(QStringLiteral("color: %1; font-weight: 700;").arg(theme::hard().name()));
  layout->addWidget(icon);

  messageLabel_ = new QLabel(this);
  messageLabel_->setWordWrap(true);  // 长消息换行而非截断
  messageLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::text0().name()));
  layout->addWidget(messageLabel_, 1);

  retryButton_ = new QPushButton(tr("立即重试"), this);
  retryButton_->setStyleSheet(QStringLiteral("color: %1; background: %2;")
                                  .arg(theme::bg0().name(), theme::accent().name()));
  layout->addWidget(retryButton_);

  auto* closeButton = new QPushButton(QStringLiteral("✕"), this);
  closeButton->setFlat(true);
  layout->addWidget(closeButton);

  connect(retryButton_, &QPushButton::clicked, this, [this]() { emit retryRequested(); });
  connect(closeButton, &QPushButton::clicked, this, [this]() { hide(); });

  hide();
}

void ErrorBanner::showError(const QString& message) {
  messageLabel_->setText(message);
  show();
}

}  // namespace alg
