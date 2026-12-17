#pragma once

#include <QColor>
#include <QMutex>
#include <QPainterPath>
#include <QQuickPaintedItem>

namespace alg {

class SmoothBorder : public QObject {
  Q_OBJECT
  Q_PROPERTY(qreal width READ width WRITE setWidth NOTIFY widthChanged FINAL)
  Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged FINAL)
 public:
  explicit SmoothBorder(QObject* parent = nullptr) : QObject(parent) {}
  qreal width() const { return width_; }
  QColor color() const { return color_; }
  void setWidth(qreal value);
  void setColor(const QColor& value);
 signals:
  void widthChanged();
  void colorChanged();
 private:
  qreal width_ = 0;
  QColor color_ = Qt::transparent;
};

// QML 的 Rectangle 外观兼容层；border.width / border.color 可继续使用。
// 共享 C++ 路径，不使用逐委托 Canvas，也不在每帧重新生成路径。
class SmoothRectItem : public QQuickPaintedItem {
  Q_OBJECT
  Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged FINAL)
  Q_PROPERTY(qreal radius READ radius WRITE setRadius NOTIFY radiusChanged FINAL)
  Q_PROPERTY(qreal smoothing READ smoothing WRITE setSmoothing NOTIFY smoothingChanged FINAL)
  Q_PROPERTY(alg::SmoothBorder* border READ border CONSTANT FINAL)
 public:
  explicit SmoothRectItem(QQuickItem* parent = nullptr);
  QColor color() const { return color_; }
  qreal radius() const { return radius_; }
  qreal smoothing() const { return smoothing_; }
  SmoothBorder* border() const { return border_; }
  void setColor(const QColor& value);
  void setRadius(qreal value);
  void setSmoothing(qreal value);
  void paint(QPainter* painter) override;
 signals:
  void colorChanged();
  void radiusChanged();
  void smoothingChanged();
 private:
  void rebuildPath();
  QColor color_ = Qt::transparent;
  qreal radius_ = 0;
  qreal smoothing_ = 0.6;
  SmoothBorder* border_ = nullptr;
  QMutex stateMutex_;
  QColor borderColor_ = Qt::transparent;
  qreal borderWidth_ = 0;
  QPainterPath path_;
};

void registerSmoothQmlTypes();

}  // namespace alg
