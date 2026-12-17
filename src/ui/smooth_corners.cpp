#include "ui/smooth_corners.h"

#include <QPainter>
#include <QtMath>

#include <algorithm>

namespace alg::ui {
namespace {

struct Corner {
  qreal a = 0;
  qreal b = 0;
  qreal c = 0;
  qreal d = 0;
  qreal p = 0;
  qreal arcLength = 0;
  qreal arcMeasure = 0;
  qreal alpha = 0;
};

Corner cornerParameters(qreal radius, qreal budget, qreal smoothing) {
  Corner out;
  if (radius <= 0) return out;
  smoothing = std::clamp(smoothing, 0.0, budget / radius - 1.0);
  out.p = (1.0 + smoothing) * radius;
  out.arcMeasure = static_cast<qreal>(M_PI_2) * (1.0 - smoothing);
  out.arcLength = qSin(out.arcMeasure / 2.0) * radius * M_SQRT2;
  out.alpha = (static_cast<qreal>(M_PI_2) - out.arcMeasure) / 2.0;
  const qreal tangent = radius * qTan(out.alpha / 2.0);
  const qreal beta = static_cast<qreal>(M_PI_4) * smoothing;
  out.c = tangent * qCos(beta);
  out.d = out.c * qTan(beta);
  out.b = (out.p - out.arcLength - out.c - out.d) / 3.0;
  out.a = 2.0 * out.b;
  return out;
}

QPointF rotated(QPointF point, int quadrant) {
  switch (quadrant) {
    case 0: return point;
    case 1: return {-point.y(), point.x()};
    case 2: return {-point.x(), -point.y()};
    default: return {point.y(), -point.x()};
  }
}

void appendArc(QPainterPath& path, const Corner& corner, int quadrant, qreal radius,
               QPointF delta) {
  const QPointF start = path.currentPosition();
  const QPointF end = start + delta;
  // 保留端点，以标准三次圆弧近似连接；两端切线与渐入/渐出曲线一致。
  const qreal handle = 4.0 / 3.0 * qTan(corner.arcMeasure / 4.0) * radius;
  const QPointF in = rotated({qCos(corner.alpha), qSin(corner.alpha)}, quadrant);
  const QPointF out = rotated(
      {qCos(corner.alpha + corner.arcMeasure), qSin(corner.alpha + corner.arcMeasure)}, quadrant);
  path.cubicTo(start + in * handle, end - out * handle, end);
}

void appendCorner(QPainterPath& path, const Corner& c, int quadrant, qreal radius,
                  QPointF arcDelta, QPointF c1, QPointF c2, QPointF end,
                  QPointF d1, QPointF d2, QPointF d3) {
  // 上游使用 SVG 相对坐标；QPainterPath::cubicTo 的三个点均为绝对坐标。
  const QPointF firstStart = path.currentPosition();
  path.cubicTo(firstStart + c1, firstStart + c2, firstStart + end);
  appendArc(path, c, quadrant, radius, arcDelta);
  const QPointF lastStart = path.currentPosition();
  path.cubicTo(lastStart + d1, lastStart + d2, lastStart + d3);
}

}  // namespace

QPainterPath smoothRectanglePath(const QRectF& rect, qreal radius, qreal smoothing) {
  QPainterPath path;
  if (rect.width() <= 0 || rect.height() <= 0) return path;
  const qreal budget = qMin(rect.width(), rect.height()) / 2.0;
  radius = qBound<qreal>(0.0, radius, budget);
  if (radius <= 0) {
    path.addRect(rect);
    return path;
  }
  const Corner c = cornerParameters(radius, budget, smoothing);
  const qreal w = rect.width();
  const qreal h = rect.height();
  path.moveTo(rect.left() + w - c.p, rect.top());

  appendCorner(path, c, 0, radius, {c.arcLength, c.arcLength},
               {c.a, 0}, {c.a + c.b, 0}, {c.a + c.b + c.c, c.d},
               {c.d, c.c}, {c.d, c.b + c.c}, {c.d, c.a + c.b + c.c});
  path.lineTo(rect.right(), rect.top() + h - c.p);
  appendCorner(path, c, 1, radius, {-c.arcLength, c.arcLength},
               {0, c.a}, {0, c.a + c.b}, {-c.d, c.a + c.b + c.c},
               {-c.c, c.d}, {-c.b - c.c, c.d}, {-c.a - c.b - c.c, c.d});
  path.lineTo(rect.left() + c.p, rect.bottom());
  appendCorner(path, c, 2, radius, {-c.arcLength, -c.arcLength},
               {-c.a, 0}, {-c.a - c.b, 0}, {-c.a - c.b - c.c, -c.d},
               {-c.d, -c.c}, {-c.d, -c.b - c.c}, {-c.d, -c.a - c.b - c.c});
  path.lineTo(rect.left(), rect.top() + c.p);
  appendCorner(path, c, 3, radius, {c.arcLength, -c.arcLength},
               {0, -c.a}, {0, -c.a - c.b}, {c.d, -c.a - c.b - c.c},
               {c.c, -c.d}, {c.b + c.c, -c.d}, {c.a + c.b + c.c, -c.d});
  path.closeSubpath();
  return path;
}

void paintSmoothSurface(QPainter* painter, const QRectF& rect, qreal radius,
                        const QColor& fill, const QColor& stroke, qreal borderWidth) {
  if (!painter || rect.isEmpty()) return;
  painter->save();
  painter->setRenderHint(QPainter::Antialiasing, true);
  const qreal inset = borderWidth > 0 ? borderWidth / 2.0 : 0.0;
  const QPainterPath path = smoothRectanglePath(rect.adjusted(inset, inset, -inset, -inset), radius);
  if (fill.alpha() > 0) {
    painter->setPen(Qt::NoPen);
    painter->setBrush(fill);
    painter->drawPath(path);
  }
  if (borderWidth > 0 && stroke.alpha() > 0) {
    QPen pen(stroke, borderWidth);
    pen.setCosmetic(true);
    painter->setPen(pen);
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(path);
  }
  painter->restore();
}

}  // namespace alg::ui
