#include "ui/error_banner.h"

#include <QEvent>
#include <QFontMetrics>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QPropertyAnimation>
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
  layout->setContentsMargins(18, 10, 18, 10);
  layout->setSpacing(8);

  iconLabel_ = new QLabel(QStringLiteral("●"), this);
  iconLabel_->setObjectName(QStringLiteral("toastIcon"));
  layout->addWidget(iconLabel_, 0, Qt::AlignVCenter);

  messageLabel_ = new QLabel(this);
  messageLabel_->setObjectName(QStringLiteral("toastMessage"));
  messageLabel_->setWordWrap(false);
  messageLabel_->setAlignment(Qt::AlignCenter);
  layout->addWidget(messageLabel_, 1);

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

  refreshTheme();
}

void ErrorBanner::refreshTheme() {
  // 必须用 QFrame#errorBanner（与全局 QSS 同特异性），且挂在组件自身 stylesheet 上，
  // 才能在 app 切主题后覆盖 QToolTip/QLabel 等继承色，避免「背景变了字还是反色」。
  setStyleSheet(QStringLiteral(
                    "QFrame#errorBanner {"
                    "  background: %1;"
                    "  border: 1px solid %2;"
                    "  border-radius: 10px;"
                    "}"
                    "QLabel#toastIcon {"
                    "  color: %3;"
                    "  font-size: 9px;"
                    "  background: transparent;"
                    "}"
                    "QLabel#toastMessage {"
                    "  color: %4;"
                    "  font-size: 13px;"
                    "  background: transparent;"
                    "}")
                    .arg(theme::bg1().name(), theme::bg3().name(), theme::easy().name(),
                         theme::text0().name()));
}

void ErrorBanner::showToast(const QString& message, int durationMs) {
  present(message, durationMs);
}

void ErrorBanner::showError(const QString& message, int durationMs) {
  present(message, durationMs);
}

void ErrorBanner::present(const QString& message, int durationMs) {
  refreshTheme();
  messageLabel_->setText(message);
  messageLabel_->setAlignment(Qt::AlignCenter);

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
  const int contentW = fm.horizontalAdvance(messageLabel_->text()) + 54;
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
