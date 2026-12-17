#include "ui/toolchain_overlay.h"

#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QResizeEvent>
#include <QVBoxLayout>

#include "core/toolchain_manager.h"
#include "ui/smooth_widgets.h"
#include "ui/theme_palette.h"

namespace alg {

namespace {

// ToolchainInfo 目前无 errorCode 字段（core 禁改），按状态映射错误码展示
// （TDD 16：0xE001 = 工具链缺失/损坏）。
QString toolchainErrorCode(ToolchainStatus status) {
  return status == ToolchainStatus::Ready ? QStringLiteral("E000") : QStringLiteral("E001");
}

QString toolchainErrorLabel(ToolchainStatus status) {
  switch (status) {
    case ToolchainStatus::Missing:
      return QStringLiteral("ToolchainMissing");
    case ToolchainStatus::Broken:
      return QStringLiteral("ToolchainBroken");
    case ToolchainStatus::Ready:
      return QStringLiteral("ToolchainReady");
  }
  return QStringLiteral("ToolchainUnknown");
}

}  // namespace

ToolchainOverlay::ToolchainOverlay(QWidget* parent) : QWidget(parent) {
  setAttribute(Qt::WA_TranslucentBackground);
  hide();

  dim_ = new QWidget(this);
  dim_->setObjectName(QStringLiteral("toolchainDim"));
  auto* dimLayout = new QVBoxLayout(dim_);
  dimLayout->addStretch(1);

  card_ = new SmoothFrame(dim_);
  card_->setObjectName(QStringLiteral("toolchainCard"));
  auto* cardLayout = new QVBoxLayout(card_);
  cardLayout->setContentsMargins(24, 24, 24, 24);
  cardLayout->setSpacing(12);

  auto* section = new QLabel(tr("工具链"), card_);
  section->setObjectName(QStringLiteral("panelTitle"));
  cardLayout->addWidget(section);

  titleLabel_ = new QLabel(tr("编译器不可用"), card_);
  cardLayout->addWidget(titleLabel_);

  errorCodeLabel_ = new QLabel(card_);
  errorCodeLabel_->setWordWrap(true);
  cardLayout->addWidget(errorCodeLabel_);

  messageLabel_ = new QLabel(card_);
  messageLabel_->setWordWrap(true);
  cardLayout->addWidget(messageLabel_);

  auto* buttonRow = new QHBoxLayout;
  buttonRow->addStretch(1);
  chooseButton_ = new SmoothButton(tr("手动选择 g++.exe…"), card_);
  diagnosticsButton_ = new SmoothButton(tr("打开诊断日志"), card_);
  retryButton_ = new SmoothButton(tr("重新检测"), card_);
  retryButton_->setObjectName(QStringLiteral("primaryButton"));
  buttonRow->addWidget(chooseButton_);
  buttonRow->addWidget(diagnosticsButton_);
  buttonRow->addWidget(retryButton_);
  cardLayout->addLayout(buttonRow);

  dimLayout->addWidget(card_, 0, Qt::AlignCenter);
  dimLayout->addStretch(1);

  applyStyles();

  connect(retryButton_, &QPushButton::clicked, this, [this]() { emit retryRequested(); });
  connect(diagnosticsButton_, &QPushButton::clicked, this,
          [this]() { emit openDiagnosticsRequested(); });
  connect(chooseButton_, &QPushButton::clicked, this, [this]() {
    const QString path =
        QFileDialog::getOpenFileName(this, tr("选择 g++.exe"), QString(), tr("编译器 (g++.exe)"));
    if (!path.isEmpty()) emit pathSelected(path);
  });
}

void ToolchainOverlay::applyStyles() {
  if (!dim_ || !card_ || !titleLabel_ || !messageLabel_ || !errorCodeLabel_) return;
  const QColor dimColor = theme::overlayDim();
  dim_->setStyleSheet(QStringLiteral("background: rgba(%1, %2, %3, %4);")
                          .arg(dimColor.red())
                          .arg(dimColor.green())
                          .arg(dimColor.blue())
                          .arg(dimColor.alpha()));
  static_cast<SmoothFrame*>(card_)->setSurface(theme::bg1(), theme::bg3(), 12);
  card_->setStyleSheet(
      QStringLiteral("QFrame#toolchainCard { background: transparent; border: none; }"));
  titleLabel_->setStyleSheet(
      QStringLiteral("font-size: 18px; font-weight: 600; color: %1;").arg(theme::text0().name()));
  messageLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::text1().name()));
  errorCodeLabel_->setStyleSheet(QStringLiteral("color: %1; font-family: \"Consolas\";")
                                     .arg(theme::medium().name()));
}

void ToolchainOverlay::refreshTheme() {
  applyStyles();
}

void ToolchainOverlay::showToolchain(const ToolchainInfo& info) {
  const bool ready = info.status == ToolchainStatus::Ready;
  QString text;
  switch (info.status) {
    case ToolchainStatus::Missing:
      text = tr("未检测到 g++。请安装 MinGW 或使用“手动选择 g++.exe”指定编译器。");
      break;
    case ToolchainStatus::Broken:
      text = tr("检测到 g++ 但无法正常执行：%1").arg(info.error);
      break;
    case ToolchainStatus::Ready:
      text = tr("g++ %1（%2）").arg(info.version, info.compilerPath);
      break;
  }
  errorCodeLabel_->setVisible(!ready);
  errorCodeLabel_->setText(QStringLiteral("0x%1 · %2")
                               .arg(toolchainErrorCode(info.status),
                                    toolchainErrorLabel(info.status)));
  messageLabel_->setText(text);
  if (parentWidget()) setGeometry(parentWidget()->rect());
  show();
  raise();
}

void ToolchainOverlay::resizeEvent(QResizeEvent* event) {
  QWidget::resizeEvent(event);
  if (parentWidget()) setGeometry(parentWidget()->rect());
}

}  // namespace alg
