#pragma once

#include <QStatusBar>

class QQuickWidget;

namespace alg {

class QmlTheme;
class StatusBarModel;

class StatusBar : public QStatusBar {
  Q_OBJECT

 public:
  explicit StatusBar(QWidget* parent = nullptr);
  ~StatusBar() override;

  void setCursorPosition(int line, int column);
  void setLanguageStandard(const QString& standard);
  void setSessionStatus(const QString& username);
  void setToolchainStatus(const QString& text);
  void setToolchainName(const QString& name);
  void setBusy(bool busy);
  void setNetworkStatus(const QString& text);
  void refreshTheme();

 private:
  void setupQuickView();
  void updateStatusIndicator();

  QQuickWidget* quickView_ = nullptr;
  StatusBarModel* statusModel_ = nullptr;
  QmlTheme* qmlTheme_ = nullptr;
  bool busy_ = false;
};

}  // namespace alg
