#include "ui/smooth_item.h"

#include <QPainter>
#include <QMutexLocker>
#include <QQmlEngine>

#include "ui/smooth_corners.h"

namespace alg {

void SmoothBorder::setWidth(qreal value) {
  value = qMax<qreal>(0, value);
  if (qFuzzyCompare(width_, value)) return;
  width_ = value;
  emit widthChanged();
}

void SmoothBorder::setColor(const QColor& value) {
  if (color_ == value) return;
  color_ = value;
  emit colorChanged();
}

SmoothRectItem::SmoothRectItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
  setAntialiasing(true);
  setOpaquePainting(false);
  border_ = new SmoothBorder(this);
  // 分组属性只由 C++ 父子关系管理，禁止 QML GC 接管其生命周期。
  QQmlEngine::setObjectOwnership(border_, QQmlEngine::CppOwnership);
  connect(border_, &SmoothBorder::widthChanged, this, [this]() { rebuildPath(); });
  connect(border_, &SmoothBorder::colorChanged, this, [this]() {
    {
      QMutexLocker locker(&stateMutex_);
      borderColor_ = border_->color();
    }
    update();
  });
  connect(this, &QQuickItem::widthChanged, this, [this]() { rebuildPath(); });
  connect(this, &QQuickItem::heightChanged, this, [this]() { rebuildPath(); });
}

void SmoothRectItem::setColor(const QColor& value) {
  {
    QMutexLocker locker(&stateMutex_);
    if (color_ == value) return;
    color_ = value;
  }
  emit colorChanged();
  update();
}

void SmoothRectItem::setRadius(qreal value) {
  value = qMax<qreal>(0, value);
  if (qFuzzyCompare(radius_, value)) return;
  radius_ = value;
  emit radiusChanged();
  rebuildPath();
}

void SmoothRectItem::setSmoothing(qreal value) {
  value = qBound<qreal>(0, value, 1);
  if (qFuzzyCompare(smoothing_, value)) return;
  smoothing_ = value;
  emit smoothingChanged();
  rebuildPath();
}

void SmoothRectItem::rebuildPath() {
  {
    // Qt Quick 可在渲染线程执行 paint；路径与颜色快照不能同时被 GUI 线程改写。
    QMutexLocker locker(&stateMutex_);
    borderWidth_ = border_->width();
    const qreal inset = borderWidth_ / 2.0;
    path_ = ui::smoothRectanglePath(QRectF(0, 0, width(), height()).adjusted(
                                        inset, inset, -inset, -inset),
                                    radius_, smoothing_);
  }
  update();
}

void SmoothRectItem::paint(QPainter* painter) {
  QMutexLocker locker(&stateMutex_);
  if (color_.alpha() > 0) {
    painter->setPen(Qt::NoPen);
    painter->setBrush(color_);
    painter->drawPath(path_);
  }
  if (borderWidth_ > 0 && borderColor_.alpha() > 0) {
    QPen pen(borderColor_, borderWidth_);
    pen.setCosmetic(true);
    painter->setPen(pen);
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(path_);
  }
}

void registerSmoothQmlTypes() {
  static const bool registered = []() {
    qmlRegisterType<alg::SmoothRectItem>("AlgoIDE", 1, 0, "Squircle");
    return true;
  }();
  Q_UNUSED(registered);
}

}  // namespace alg
