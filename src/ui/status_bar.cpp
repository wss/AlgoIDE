#include "ui/status_bar.h"

#include <QLabel>

#include "ui/theme_palette.h"

namespace alg {

StatusBar::StatusBar(QWidget* parent) : QStatusBar(parent) {
  setSizeGripEnabled(true);
  setFixedHeight(28);

  statusLabel_ = new QLabel(this);
  statusLabel_->setObjectName(QStringLiteral("statusReady"));
  statusLabel_->setToolTip(tr("运行状态（就绪 / 忙碌：编译·运行·测试·提交）"));
  addWidget(statusLabel_);

  cursorLabel_ = new QLabel(tr("行 1, 列 1"), this);
  cursorLabel_->setObjectName(QStringLiteral("statusCursor"));
  cursorLabel_->setToolTip(tr("光标位置（行, 列）"));
  addWidget(cursorLabel_);

  standardLabel_ = new QLabel(tr("C++17"), this);
  standardLabel_->setObjectName(QStringLiteral("statusStandard"));
  standardLabel_->setToolTip(tr("当前编译标准（与 LeetCode 判题环境一致）"));
  addWidget(standardLabel_);

  encodingLabel_ = new QLabel(tr("UTF-8"), this);
  encodingLabel_->setObjectName(QStringLiteral("statusEncoding"));
  encodingLabel_->setToolTip(tr("源文件编码：UTF-8"));
  addPermanentWidget(encodingLabel_);

  sessionLabel_ = new QLabel(tr("未登录"), this);
  sessionLabel_->setObjectName(QStringLiteral("statusSession"));
  sessionLabel_->setMaximumWidth(220);
  sessionLabel_->setToolTip(tr("登录状态（账号 → 登录）"));
  addPermanentWidget(sessionLabel_);

  toolchainLabel_ = new QLabel(tr("工具链：检测中…"), this);
  toolchainLabel_->setObjectName(QStringLiteral("statusToolchain"));
  toolchainLabel_->setToolTip(tr("编译工具链状态"));
  addPermanentWidget(toolchainLabel_);

  networkLabel_ = new QLabel(this);
  networkLabel_->setObjectName(QStringLiteral("statusNetwork"));
  networkLabel_->setToolTip(tr("网络状态：不可用（会话校验失败）"));
  networkLabel_->hide();
  addPermanentWidget(networkLabel_);
  applyColors();
}

void StatusBar::applyColors() {
  const QString dim =
      QStringLiteral("color: %1; padding: 0 8px; font-size: 11px;").arg(theme::text1().name());
  for (QLabel* label :
       {cursorLabel_, standardLabel_, encodingLabel_, sessionLabel_, toolchainLabel_})
    label->setStyleSheet(dim);
  networkLabel_->setStyleSheet(
      QStringLiteral("color: %1; padding: 0 8px; font-size: 11px;").arg(theme::medium().name()));
  updateStatusIndicator();
}

void StatusBar::updateStatusIndicator() {
  if (!statusLabel_) return;
  statusLabel_->setText(busy_ ? tr("● 忙碌…") : tr("● 就绪"));
  statusLabel_->setStyleSheet(QStringLiteral("color: %1; padding: 0 8px; font-size: 11px;")
                                  .arg(busy_ ? theme::medium().name() : theme::easy().name()));
}

void StatusBar::refreshTheme() {
  applyColors();
}

void StatusBar::setBusy(bool busy) {
  busy_ = busy;
  updateStatusIndicator();
}

void StatusBar::setCursorPosition(int line, int column) {
  cursorLabel_->setText(line <= 0 ? tr("行 1, 列 1") : tr("行 %1, 列 %2").arg(line).arg(column));
}

void StatusBar::setLanguageStandard(const QString& standard) {
  standardLabel_->setText(standard);
}

void StatusBar::setSessionStatus(const QString& username) {
  const QString fullText = username.isEmpty() ? tr("未登录") : tr("已登录：%1").arg(username);
  sessionLabel_->setText(sessionLabel_->fontMetrics().elidedText(fullText, Qt::ElideRight, 200));
  sessionLabel_->setToolTip(fullText);
}

void StatusBar::setToolchainStatus(const QString& text) {
  toolchainLabel_->setText(text);
  toolchainLabel_->setToolTip(text);
}

void StatusBar::setToolchainName(const QString& name) {
  toolchainLabel_->setText(name.isEmpty() ? tr("工具链") : name);
  toolchainLabel_->setToolTip(name);
}

void StatusBar::setNetworkStatus(const QString& text) {
  networkLabel_->setText(text);
  networkLabel_->setVisible(!text.isEmpty());
}

}  // namespace alg
