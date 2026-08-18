#pragma once

#include <QObject>

// QML 日志面板 → C++：跟随滚动开关 + 清空显示（文件 offset 由 LogPanel 处理）。

namespace alg {

class LogPanelBridge : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool follow READ follow WRITE setFollow NOTIFY followChanged)

 public:
  explicit LogPanelBridge(QObject* parent = nullptr) : QObject(parent) {}

  bool follow() const { return follow_; }

  void setFollow(bool on) {
    if (follow_ == on) return;
    follow_ = on;
    emit followChanged();
  }

  Q_INVOKABLE void clearDisplay() { emit clearRequested(); }

 signals:
  void followChanged();
  void clearRequested();

 private:
  bool follow_ = true;
};

}  // namespace alg
