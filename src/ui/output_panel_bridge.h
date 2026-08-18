#pragma once

#include <QObject>

// QML 输出面板 → C++：子页切换 + 编译错误点击（转发为 OutputPanel::errorClicked）。

namespace alg {

class OutputPanelBridge : public QObject {
  Q_OBJECT
  Q_PROPERTY(int currentTab READ currentTab WRITE setCurrentTab NOTIFY currentTabChanged)

 public:
  explicit OutputPanelBridge(QObject* parent = nullptr) : QObject(parent) {}

  int currentTab() const { return currentTab_; }

  void setCurrentTab(int tab) {
    const int t = (tab == 1) ? 1 : 0;
    if (currentTab_ == t) return;
    currentTab_ = t;
    emit currentTabChanged();
  }

  Q_INVOKABLE void clickError(int row) {
    if (row >= 0) emit errorActivated(row);
  }

 signals:
  void currentTabChanged();
  void errorActivated(int row);

 private:
  int currentTab_ = 0;  // 0 输出 / 1 编译
};

}  // namespace alg
