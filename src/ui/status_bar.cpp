#include "ui/status_bar.h"

#include <QLabel>

#include "ui/theme_palette.h"

namespace alg {

StatusBar::StatusBar(QWidget* parent) : QStatusBar(parent) {
  // 左侧：运行状态指示（Ready 绿点 / 运行中琥珀点）+ 光标行列 + 当前标准（PRD 20.1 / D13）
  statusLabel_ = new QLabel(this);
  statusLabel_->setObjectName(QStringLiteral("statusReady"));
  statusLabel_->setToolTip(tr("运行状态（就绪 / 忙碌：编译·运行·测试·提交）"));
  addWidget(statusLabel_);

  cursorLabel_ = new QLabel(tr("行 1, 列 1"), this);
  cursorLabel_->setObjectName(QStringLiteral("statusCursor"));
  cursorLabel_->setToolTip(tr("光标位置（行, 列）"));
  addWidget(cursorLabel_);

  standardLabel_ = new QLabel(QStringLiteral("C++17"), this);
  standardLabel_->setObjectName(QStringLiteral("statusStandard"));
  standardLabel_->setToolTip(tr("当前编译标准（与 LeetCode 判题环境一致）"));
  addWidget(standardLabel_);

  // 右侧：UTF-8 编码（固定）+ 工具链名 + 会话 + 网络（常驻，addPermanentWidget）
  encodingLabel_ = new QLabel(QStringLiteral("UTF-8"), this);
  encodingLabel_->setObjectName(QStringLiteral("statusEncoding"));
  encodingLabel_->setToolTip(tr("源文件编码：UTF-8"));
  addPermanentWidget(encodingLabel_);

  sessionLabel_ = new QLabel(tr("未登录"), this);
  sessionLabel_->setObjectName(QStringLiteral("statusSession"));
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
  // 普通文字标签统一取 text1（内联色改为在 refreshTheme 中重设，M16）
  const QString dim = QStringLiteral("color: %1; padding: 0 8px;").arg(theme::text1().name());
  cursorLabel_->setStyleSheet(dim);
  standardLabel_->setStyleSheet(dim);
  encodingLabel_->setStyleSheet(dim);
  sessionLabel_->setStyleSheet(dim);
  toolchainLabel_->setStyleSheet(dim);
  networkLabel_->setStyleSheet(
      QStringLiteral("color: %1; padding: 0 8px;").arg(theme::medium().name()));
  updateStatusIndicator();
}

void StatusBar::updateStatusIndicator() {
  if (!statusLabel_) return;
  if (busy_) {
    statusLabel_->setText(tr("● 忙碌…"));
    statusLabel_->setStyleSheet(
        QStringLiteral("color: %1; padding: 0 8px;").arg(theme::medium().name()));
  } else {
    statusLabel_->setText(tr("● 就绪"));
    statusLabel_->setStyleSheet(
        QStringLiteral("color: %1; padding: 0 8px;").arg(theme::easy().name()));
  }
}

void StatusBar::refreshTheme() {
  applyColors();
}

void StatusBar::setBusy(bool busy) {
  busy_ = busy;
  updateStatusIndicator();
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

void StatusBar::setToolchainName(const QString& name) {
  toolchainLabel_->setText(name.isEmpty() ? tr("工具链") : name);
  toolchainLabel_->setToolTip(name);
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
