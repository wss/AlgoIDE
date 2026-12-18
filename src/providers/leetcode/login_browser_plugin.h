#pragma once

#include <QObject>
#include <QPointer>

#include "providers/leetcode/login_browser.h"

class QWebEngineProfile;
class QWebEngineView;
class QWidget;

namespace alg::lc {

class WebEngineLoginBrowser : public LoginBrowser {
 public:
  explicit WebEngineLoginBrowser(LoginBrowserSink* sink);
  ~WebEngineLoginBrowser() override;

  QWidget* container() override;
  void load(const QUrl& url) override;
  void clearCookies() override;

 private:
  LoginBrowserSink* sink_ = nullptr;
  QWebEngineProfile* profile_ = nullptr;
  QPointer<QWebEngineView> view_;
  QPointer<QWidget> container_;
};

class LoginBrowserPlugin : public QObject, public LoginBrowserFactory {
  Q_OBJECT
  Q_PLUGIN_METADATA(IID "org.algoide.LoginBrowserFactory/1.0")
  Q_INTERFACES(alg::lc::LoginBrowserFactory)

 public:
  LoginBrowser* create(LoginBrowserSink* sink) override;
};

}  // namespace alg::lc
