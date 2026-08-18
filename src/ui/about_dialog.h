#pragma once

#include <QDialog>

class QQuickWidget;

namespace alg {

class AboutModel;
class QmlTheme;

// 关于对话框（P3）：简介 + 许可证全文（QML 内滚动）；关闭按钮为 QWidget。
class AboutDialog : public QDialog {
  Q_OBJECT

 public:
  // initialTab: 0 = 简介，1 = 许可证
  explicit AboutDialog(const QString& version, QWidget* parent = nullptr, int initialTab = 0);
  ~AboutDialog() override;

 private:
  void setupQuickView();

  QQuickWidget* quickView_ = nullptr;
  AboutModel* aboutModel_ = nullptr;
  QmlTheme* qmlTheme_ = nullptr;
};

}  // namespace alg
