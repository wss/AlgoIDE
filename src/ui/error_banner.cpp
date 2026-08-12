#include "ui/error_banner.h"

#include <QEvent>
#include <QFontMetrics>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QTimer>
#include <QWidget>

#include "ui/theme_palette.h"

namespace alg {

ErrorBanner::ErrorBanner(QWidget* parent) : QFrame(parent) {
  setObjectName(QStringLiteral("errorBanner"));
  setAttribute(Qt::WA_StyledBackground, true);
  hide();

  if (parent) parent->installEventFilter(this);

  auto* layout = new QHBoxLayout(this);
  layout->setContentsMargins(18, 10, 14, 10);
  layout->setSpacing(10);

  auto* icon = new QLabel(QStringLiteral("●"), this);
  icon->setObjectName(QStringLiteral("toastIcon"));
  icon->setStyleSheet(QStringLiteral("color: %1; font-size: 9px;").arg(theme::medium().name()));
  layout->addWidget(icon, 0, Qt::AlignVCenter);

  messageLabel_ = new QLabel(this);
  messageLabel_->setObjectName(QStringLiteral("toastMessage"));
  messageLabel_->setWordWrap(false);
  messageLabel_->setAlignment(Qt::AlignCenter);
  messageLabel_->setStyleSheet(
      QStringLiteral("color: %1; font-size: 13px;").arg(theme::text0().name()));
  layout->addWidget(messageLabel_, 1);

  retryButton_ = new QPushButton(tr("立即重试"), this);
  retryButton_->setObjectName(QStringLiteral("primaryButton"));
  retryButton_->hide();
  layout->addWidget(retryButton_);

  auto* closeButton = new QPushButton(QStringLiteral("✕"), this);
  closeButton->setObjectName(QStringLiteral("toastClose"));
  closeButton->setFlat(true);
  closeButton->setFixedSize(22, 22);
  layout->addWidget(closeButton);

  opacity_ = new QGraphicsOpacityEffect(this);
  opacity_->setOpacity(1.0);
  setGraphicsEffect(opacity_);

  fade_ = new QPropertyAnimation(opacity_, "opacity", this);
  fade_->setDuration(380);
  connect(fade_, &QPropertyAnimation::finished, this, [this]() {
    if (opacity_ && opacity_->opacity() <= 0.01) hide();
  });

  hideTimer_ = new QTimer(this);
  hideTimer_->setSingleShot(true);
  connect(hideTimer_, &QTimer::timeout, this, &ErrorBanner::startFadeOut);

  connect(retryButton_, &QPushButton::clicked, this, [this]() {
    hideTimer_->stop();
    fade_->stop();
    hide();
    emit retryRequested();
  });
  connect(closeButton, &QPushButton::clicked, this, [this]() {
    hideTimer_->stop();
    startFadeOut();
  });

  setStyleSheet(QStringLiteral(
                    "#errorBanner {"
                    "  background: %1;"
                    "  border: 1px solid %2;"
                    "  border-radius: 10px;"
                    "}"
                    "#toastClose { color: %3; padding: 0; }"
                    "#toastClose:hover { color: %4; }")
                    .arg(theme::bg1().name(), theme::bg3().name(), theme::text2().name(),
                         theme::text0().name()));
}

void ErrorBanner::showToast(const QString& message, int durationMs) {
  present(message, false, durationMs);
}

void ErrorBanner::showError(const QString& message, int durationMs) {
  present(message, true, durationMs);
}

void ErrorBanner::present(const QString& message, bool withRetry, int durationMs) {
  messageLabel_->setText(message);
  messageLabel_->setAlignment(withRetry ? (Qt::AlignVCenter | Qt::AlignLeft) : Qt::AlignCenter);
  retryButton_->setVisible(withRetry);
  if (auto* closeBtn = findChild<QPushButton*>(QStringLiteral("toastClose")))
    closeBtn->setVisible(withRetry);
  if (auto* icon = findChild<QLabel*>(QStringLiteral("toastIcon"))) icon->setVisible(withRetry);

  fade_->stop();
  opacity_->setOpacity(1.0);
  show();
  raise();
  reposition();
  hideTimer_->stop();
  if (durationMs > 0) hideTimer_->start(durationMs);
}

void ErrorBanner::reposition() {
  QWidget* host = parentWidget();
  if (!host) return;

  const QFontMetrics fm(messageLabel_->font());
  int contentW = fm.horizontalAdvance(messageLabel_->text()) + 36;
  if (retryButton_->isVisible()) contentW += retryButton_->sizeHint().width() + 40;
  if (findChild<QPushButton*>(QStringLiteral("toastClose")) &&
      findChild<QPushButton*>(QStringLiteral("toastClose"))->isVisible())
    contentW += 28;
  if (findChild<QLabel*>(QStringLiteral("toastIcon")) &&
      findChild<QLabel*>(QStringLiteral("toastIcon"))->isVisible())
    contentW += 18;

  const int w = qBound(168, contentW, qMin(360, host->width() - 48));
  setFixedWidth(w);
  adjustSize();
  setFixedHeight(qMax(40, sizeHint().height()));

  const int x = (host->width() - width()) / 2;
  move(qMax(8, x), 18);
}

void ErrorBanner::startFadeOut() {
  if (!isVisible()) return;
  fade_->stop();
  fade_->setStartValue(opacity_->opacity());
  fade_->setEndValue(0.0);
  fade_->start();
}

bool ErrorBanner::eventFilter(QObject* watched, QEvent* event) {
  if (watched == parentWidget() && event->type() == QEvent::Resize && isVisible())
    reposition();
  return QFrame::eventFilter(watched, event);
}

}  // namespace alg
