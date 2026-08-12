#include "ui/toolchain_overlay.h"

#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QResizeEvent>
#include <QVBoxLayout>

#include "core/toolchain_manager.h"
#include "ui/theme_palette.h"

namespace alg {

ToolchainOverlay::ToolchainOverlay(QWidget* parent) : QWidget(parent) {
  setAttribute(Qt::WA_TranslucentBackground);
  hide();

  auto* dim = new QWidget(this);
  const QColor dimColor = theme::overlayDim();
  dim->setStyleSheet(QStringLiteral("background: rgba(%1, %2, %3, %4);")
                         .arg(dimColor.red())
                         .arg(dimColor.green())
                         .arg(dimColor.blue())
                         .arg(dimColor.alpha()));
  auto* dimLayout = new QVBoxLayout(dim);
  dimLayout->addStretch(1);

  auto* card = new QFrame(dim);
  card->setStyleSheet(
      QStringLiteral("QFrame { background: %1; border: 1px solid %2; border-radius: 8px; }")
          .arg(theme::bg1().name(), theme::bg3().name()));
  auto* cardLayout = new QVBoxLayout(card);

  auto* title = new QLabel(tr("工具链不可用"), card);
  title->setStyleSheet(
      QStringLiteral("font-size: 18px; font-weight: 700; color: %1;").arg(theme::hard().name()));
  cardLayout->addWidget(title);

  messageLabel_ = new QLabel(card);
  messageLabel_->setWordWrap(true);
  messageLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::text0().name()));
  cardLayout->addWidget(messageLabel_);

  auto* buttonRow = new QHBoxLayout;
  retryButton_ = new QPushButton(tr("重新检测"), card);
  chooseButton_ = new QPushButton(tr("手动选择 g++.exe…"), card);
  buttonRow->addWidget(retryButton_);
  buttonRow->addWidget(chooseButton_);
  buttonRow->addStretch(1);
  cardLayout->addLayout(buttonRow);

  dimLayout->addWidget(card, 0, Qt::AlignCenter);
  dimLayout->addStretch(1);

  connect(retryButton_, &QPushButton::clicked, this, [this]() { emit retryRequested(); });
  connect(chooseButton_, &QPushButton::clicked, this, [this]() {
    const QString path =
        QFileDialog::getOpenFileName(this, tr("选择 g++.exe"), QString(), tr("编译器 (g++.exe)"));
    if (!path.isEmpty()) emit pathSelected(path);
  });
}

void ToolchainOverlay::showToolchain(const ToolchainInfo& info) {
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
