#include "ui/status_bar.h"

#include <QLabel>

#include "ui/theme_palette.h"

namespace alg {

StatusBar::StatusBar(QWidget* parent) : QStatusBar(parent) {
  sessionLabel_ = new QLabel(tr("未登录"), this);
  sessionLabel_->setObjectName(QStringLiteral("statusSession"));
  sessionLabel_->setStyleSheet(
      QStringLiteral("color: %1; padding: 0 8px;").arg(theme::text1().name()));
  sessionLabel_->setToolTip(tr("登录状态（账号 → 登录）"));
  addPermanentWidget(sessionLabel_);

  toolchainLabel_ = new QLabel(tr("工具链：检测中…"), this);
  toolchainLabel_->setObjectName(QStringLiteral("statusToolchain"));
  toolchainLabel_->setStyleSheet(
      QStringLiteral("color: %1; padding: 0 8px;").arg(theme::text1().name()));
  toolchainLabel_->setToolTip(tr("编译工具链状态"));
  addPermanentWidget(toolchainLabel_);

  networkLabel_ = new QLabel(this);
  networkLabel_->setObjectName(QStringLiteral("statusNetwork"));
  networkLabel_->setStyleSheet(
      QStringLiteral("color: %1; padding: 0 8px;").arg(theme::medium().name()));
  networkLabel_->setToolTip(tr("网络状态：不可用（会话校验失败）"));
  networkLabel_->hide();
  addPermanentWidget(networkLabel_);
}

void StatusBar::setSessionStatus(const QString& username) {
  sessionLabel_->setText(username.isEmpty() ? tr("未登录") : tr("已登录：%1").arg(username));
}

void StatusBar::setToolchainStatus(const QString& text) {
  toolchainLabel_->setText(text);
  toolchainLabel_->setToolTip(text);
}

void StatusBar::setNetworkStatus(const QString& text) {
  if (text.isEmpty()) {
    networkLabel_->hide();
    networkLabel_->clear();
    return;
  }
  networkLabel_->setText(text);
  networkLabel_->show();
}

}  // namespace alg
