#pragma once

#include <QColor>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPolygon>

namespace alg::toolbar_icons {

inline QIcon play(const QColor& color) {
  QPixmap pm(32, 32);
  pm.fill(Qt::transparent);
  QPainter p(&pm);
  p.setRenderHint(QPainter::Antialiasing);
  p.setBrush(color);
  p.setPen(Qt::NoPen);
  const QPoint pts[] = {{10, 7}, {10, 25}, {25, 16}};
  p.drawPolygon(pts, 3);
  return QIcon(pm);
}

inline QIcon flask(const QColor& color) {
  QPixmap pm(32, 32);
  pm.fill(Qt::transparent);
  QPainter p(&pm);
  p.setRenderHint(QPainter::Antialiasing);
  p.setPen(QPen(color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  p.setBrush(Qt::NoBrush);
  p.drawLine(12, 8, 12, 14);
  p.drawLine(20, 8, 20, 14);
  p.drawLine(10, 8, 22, 8);
  QPainterPath path;
  path.moveTo(12, 14);
  path.lineTo(8, 26);
  path.lineTo(24, 26);
  path.lineTo(20, 14);
  path.closeSubpath();
  p.setBrush(QColor(color.red(), color.green(), color.blue(), 60));
  p.drawPath(path);
  return QIcon(pm);
}

inline QIcon upload(const QColor& color) {
  QPixmap pm(32, 32);
  pm.fill(Qt::transparent);
  QPainter p(&pm);
  p.setRenderHint(QPainter::Antialiasing);
  p.setPen(QPen(color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  p.setBrush(Qt::NoBrush);
  p.drawLine(16, 22, 16, 8);
  p.drawLine(16, 8, 11, 13);
  p.drawLine(16, 8, 21, 13);
  p.drawLine(8, 24, 24, 24);
  return QIcon(pm);
}

inline QIcon bug(const QColor& color) {
  QPixmap pm(32, 32);
  pm.fill(Qt::transparent);
  QPainter p(&pm);
  p.setRenderHint(QPainter::Antialiasing);
  p.setPen(QPen(color, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  p.setBrush(QColor(color.red(), color.green(), color.blue(), 50));
  p.drawEllipse(QRectF(11, 10, 10, 14));
  p.drawLine(11, 14, 7, 11);
  p.drawLine(21, 14, 25, 11);
  p.drawLine(11, 18, 7, 20);
  p.drawLine(21, 18, 25, 20);
  p.drawLine(14, 10, 12, 6);
  p.drawLine(18, 10, 20, 6);
  return QIcon(pm);
}

}  // namespace alg::toolbar_icons
