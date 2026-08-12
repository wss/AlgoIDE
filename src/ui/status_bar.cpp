#include "ui/status_bar.h"

#include <QLabel>

#include "ui/theme_palette.h"

namespace alg {

StatusBar::StatusBar(QWidget* parent) : QStatusBar(parent) {
  sessionLabel_ = new QLabel(tr("未登录"), this);
  sessionLabel_->setStyleSheet(
      QStringLiteral("color: %1; padding: 0 8px;").arg(theme::text1().name()));
  addPermanentWidget(sessionLabel_);

  toolchainLabel_ = new QLabel(tr("工具链：检测中…"), this);
  toolchainLabel_->setStyleSheet(
      QStringLiteral("color: %1; padding: 0 8px;").arg(theme::text1().name()));
  addPermanentWidget(toolchainLabel_);
}

void StatusBar::setSessionStatus(const QString& username) {
  sessionLabel_->setText(username.isEmpty() ? tr("未登录") : tr("已登录：%1").arg(username));
}

void StatusBar::setToolchainStatus(const QString& text) {
  toolchainLabel_->setText(text);
}

}  // namespace alg
