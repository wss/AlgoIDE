#pragma once

#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QToolButton>

namespace alg {

// QSS 无法表达 squircle；这些轻量子类仅自绘表面，文字、图标、光标、
// 选区、快捷键和动作分发继续由 Qt 控件完成。
class SmoothFrame : public QFrame {
  Q_OBJECT
 public:
  explicit SmoothFrame(QWidget* parent = nullptr);
  void setSurface(const QColor& fill, const QColor& stroke, qreal radius);
  void setClipToShape(bool enabled);
 protected:
  void paintEvent(QPaintEvent* event) override;
  void resizeEvent(QResizeEvent* event) override;
 private:
  void updateShapeMask();
  QColor fill_;
  QColor stroke_;
  qreal radius_ = 8;
  bool clipToShape_ = false;
};

class SmoothLabel : public QLabel {
  Q_OBJECT
 public:
  explicit SmoothLabel(const QString& text = QString(), QWidget* parent = nullptr);
  void setSurface(const QColor& fill, const QColor& stroke, qreal radius);
 protected:
  void paintEvent(QPaintEvent* event) override;
 private:
  QColor fill_;
  QColor stroke_;
  qreal radius_ = 6;
};

class SmoothLineEdit : public QLineEdit {
  Q_OBJECT
 public:
  explicit SmoothLineEdit(QWidget* parent = nullptr);
 protected:
  void paintEvent(QPaintEvent* event) override;
};

class SmoothButton : public QPushButton {
  Q_OBJECT
 public:
  using QPushButton::QPushButton;
 protected:
  void paintEvent(QPaintEvent* event) override;
};

class SmoothToolButton : public QToolButton {
  Q_OBJECT
 public:
  using QToolButton::QToolButton;
 protected:
  void paintEvent(QPaintEvent* event) override;
};

class SmoothMenu : public QMenu {
  Q_OBJECT
 public:
  explicit SmoothMenu(QWidget* parent = nullptr);
 protected:
  void paintEvent(QPaintEvent* event) override;
};

}  // namespace alg
