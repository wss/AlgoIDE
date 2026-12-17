#include "ui/smooth_widgets.h"

#include <QPainter>
#include <QResizeEvent>
#include <QStyle>
#include <QStyleOption>

#include "ui/smooth_corners.h"
#include "ui/theme_palette.h"

namespace alg {
namespace {

struct ButtonColors {
  QColor fill;
  QColor stroke;
  QColor ink;
};

bool isPrimary(const QWidget* button) {
  const QString name = button->objectName();
  return name == QLatin1String("primaryButton") ||
         name == QLatin1String("loginConnectButton") ||
         name == QLatin1String("loginRetryButton");
}

ButtonColors buttonColors(const QWidget* button, QStyle::State state) {
  const bool enabled = state & QStyle::State_Enabled;
  const bool pressed = state & (QStyle::State_Sunken | QStyle::State_On);
  const bool hovered = state & QStyle::State_MouseOver;
  const bool flat = button->property("flat").toBool();
  const bool danger = button->objectName() == QLatin1String("dangerButton") ||
                      button->objectName() == QLatin1String("loginLogoutButton");
  if (!enabled) return {theme::bg2(), theme::bg3(), theme::text2()};
  if (isPrimary(button)) {
    QColor fill = theme::solid();
    if (pressed)
      fill = theme::isDark() ? fill.darker(118) : fill.lighter(135);
    else if (hovered)
      fill = theme::isDark() ? fill.darker(108) : fill.lighter(118);
    return {fill, fill, theme::solidInk()};
  }
  if (danger) {
    QColor fill = Qt::transparent;
    if (pressed)
      fill = theme::bg3();
    else if (hovered) {
      fill = theme::hard();
      fill.setAlpha(theme::isDark() ? 40 : 24);
    }
    return {fill, theme::hard(), theme::hard()};
  }
  if (flat && !hovered && !pressed && !(state & QStyle::State_HasFocus))
    return {Qt::transparent, Qt::transparent, theme::text0()};
  QColor fill = theme::bg2();
  if (pressed)
    fill = theme::pressedBg();
  else if (hovered)
    fill = theme::isDark() ? theme::bg3() : theme::bg0();
  const bool toolbarPrimary = button->objectName() == QLatin1String("primaryToolButton");
  return {fill, toolbarPrimary ? theme::lineAccent() : theme::bg3(), theme::text0()};
}

void paintButtonSurface(const QWidget* button, QPainter& painter, QStyle::State state) {
  const ButtonColors colors = buttonColors(button, state);
  ui::paintSmoothSurface(&painter, QRectF(button->rect()).adjusted(0.5, 0.5, -0.5, -0.5), 5,
                         colors.fill, colors.stroke);
  if ((state & QStyle::State_HasFocus) && (state & QStyle::State_Enabled)) {
    ui::paintSmoothSurface(&painter, QRectF(button->rect()).adjusted(2.5, 2.5, -2.5, -2.5), 4,
                           Qt::transparent, theme::lineAccent());
  }
}

}  // namespace

SmoothFrame::SmoothFrame(QWidget* parent) : QFrame(parent) {
  setFrameShape(QFrame::NoFrame);
  setAttribute(Qt::WA_StyledBackground, true);
}

void SmoothFrame::setSurface(const QColor& fill, const QColor& stroke, qreal radius) {
  fill_ = fill;
  stroke_ = stroke;
  radius_ = qMax<qreal>(0, radius);
  updateShapeMask();
  update();
}

void SmoothFrame::setClipToShape(bool enabled) {
  clipToShape_ = enabled;
  updateShapeMask();
}

void SmoothFrame::updateShapeMask() {
  if (!clipToShape_ || width() <= 0 || height() <= 0) {
    clearMask();
    return;
  }
  // 只裁外容器；网页仍由原 WebEngine 管理输入、渲染和会话，不叠加鼠标遮罩。
  setMask(QRegion(ui::smoothRectanglePath(rect(), radius_).toFillPolygon().toPolygon()));
}

void SmoothFrame::paintEvent(QPaintEvent* event) {
  Q_UNUSED(event);
  QPainter painter(this);
  ui::paintSmoothSurface(&painter, rect(), radius_, fill_, stroke_);
}

void SmoothFrame::resizeEvent(QResizeEvent* event) {
  QFrame::resizeEvent(event);
  updateShapeMask();
}

SmoothLabel::SmoothLabel(const QString& text, QWidget* parent) : QLabel(text, parent) {
  setAttribute(Qt::WA_StyledBackground, true);
}

void SmoothLabel::setSurface(const QColor& fill, const QColor& stroke, qreal radius) {
  fill_ = fill;
  stroke_ = stroke;
  radius_ = qMax<qreal>(0, radius);
  setStyleSheet(QStringLiteral("QLabel { background: transparent; border: none; }"));
  update();
}

void SmoothLabel::paintEvent(QPaintEvent* event) {
  {
    QPainter painter(this);
    ui::paintSmoothSurface(&painter, rect(), radius_, fill_, stroke_);
  }
  QLabel::paintEvent(event);
}

SmoothLineEdit::SmoothLineEdit(QWidget* parent) : QLineEdit(parent) {
  setFrame(false);
  setAttribute(Qt::WA_StyledBackground, true);
  setStyleSheet(QStringLiteral(
      "QLineEdit { background: transparent; border: none; padding: 5px 8px; }"));
}

void SmoothLineEdit::paintEvent(QPaintEvent* event) {
  {
    QPainter painter(this);
    ui::paintSmoothSurface(&painter, rect(), 5, isEnabled() ? theme::bg2() : theme::bg1(),
                           hasFocus() ? theme::lineAccent() : theme::bg3());
  }
  // 保留原生文本滚动、光标、选区和密码掩码。
  QLineEdit::paintEvent(event);
}

void SmoothButton::paintEvent(QPaintEvent* event) {
  Q_UNUSED(event);
  QStyleOptionButton option;
  initStyleOption(&option);
  QPainter painter(this);
  const ButtonColors colors = buttonColors(this, option.state);
  option.palette.setColor(QPalette::ButtonText, colors.ink);
  paintButtonSurface(this, painter, option.state);
  option.rect = rect().adjusted(4, 2, -4, -2);
  style()->drawControl(QStyle::CE_PushButtonLabel, &option, &painter, this);
}

void SmoothToolButton::paintEvent(QPaintEvent* event) {
  Q_UNUSED(event);
  QStyleOptionToolButton option;
  initStyleOption(&option);
  QPainter painter(this);
  const ButtonColors colors = buttonColors(this, option.state);
  option.palette.setColor(QPalette::ButtonText, colors.ink);
  paintButtonSurface(this, painter, option.state);
  const bool menuArrow = option.features & QStyleOptionToolButton::Menu;
  option.rect = rect().adjusted(4, 2, menuArrow ? -16 : -4, -2);
  style()->drawControl(QStyle::CE_ToolButtonLabel, &option, &painter, this);
  if (menuArrow) {
    option.rect = QRect(width() - 16, 0, 14, height());
    style()->drawPrimitive(QStyle::PE_IndicatorArrowDown, &option, &painter, this);
  }
}

SmoothMenu::SmoothMenu(QWidget* parent) : QMenu(parent) {
  setProperty("smoothCorners", true);
  setAttribute(Qt::WA_TranslucentBackground, true);
  setAttribute(Qt::WA_StyledBackground, true);
}

void SmoothMenu::paintEvent(QPaintEvent* event) {
  {
    QPainter painter(this);
    ui::paintSmoothSurface(&painter, rect(), 8, theme::bg1(), theme::bg3());
    if (QAction* action = activeAction(); action && action->isEnabled()) {
      const QRect item = actionGeometry(action);
      if (!item.isNull()) {
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(Qt::NoPen);
        painter.setBrush(theme::bg2());
        painter.drawPath(ui::smoothRectanglePath(item.adjusted(2, 1, -2, -1), 5));
      }
    }
  }
  // 保留菜单项文字、快捷键、勾选、图标、分隔条及 QWidgetAction 账号头部。
  QMenu::paintEvent(event);
}

}  // namespace alg
