#include "ui/status_bar.h"

#include <QLabel>

#include "ui/theme_palette.h"

namespace alg {

StatusBar::StatusBar(QWidget* parent) : QStatusBar(parent) {
  // 左侧：光标行列 + 当前标准（PRD 20.1 状态栏）
  cursorLabel_ = new QLabel(tr("行 1, 列 1"), this);
  cursorLabel_->setObjectName(QStringLiteral("statusCursor"));
  cursorLabel_->setStyleSheet(
      QStringLiteral("color: %1; padding: 0 8px;").arg(theme::text1().name()));
  cursorLabel_->setToolTip(tr("光标位置（行, 列）"));
  addWidget(cursorLabel_);

  standardLabel_ = new QLabel(QStringLiteral("C++17"), this);
  standardLabel_->setObjectName(QStringLiteral("statusStandard"));
  standardLabel_->setStyleSheet(
      QStringLiteral("color: %1; padding: 0 8px;").arg(theme::text1().name()));
  standardLabel_->setToolTip(tr("当前编译标准（与 LeetCode 判题环境一致）"));
  addWidget(standardLabel_);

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

void StatusBar::setCursorPosition(int line, int column) {
  if (line <= 0) {
    cursorLabel_->setText(tr("行 1, 列 1"));
    return;
  }
  cursorLabel_->setText(tr("行 %1, 列 %2").arg(line).arg(column));
}

void StatusBar::setLanguageStandard(const QString& standard) {
  standardLabel_->setText(standard);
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
