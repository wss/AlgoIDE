#pragma once

#include <QtPlugin>

#include "providers/leetcode/leetcode_cookie.h"

class QUrl;
class QWidget;

namespace alg::lc {

// 主程序实现的 Cookie 接收端。插件不读写会话存储，也不参与登录状态机。
class LoginBrowserSink {
 public:
  virtual ~LoginBrowserSink() = default;
  virtual void onCookieAdded(const LeetCodeCookie& cookie) = 0;
  virtual void onCookieRemoved(const LeetCodeCookie& cookie) = 0;
};

// 登录浏览器能力边界。实现位于按需加载的 Qt 插件中，避免主程序依赖 WebEngine。
class LoginBrowser {
 public:
  virtual ~LoginBrowser() = default;

  virtual QWidget* container() = 0;
  virtual void load(const QUrl& url) = 0;
  virtual void clearCookies() = 0;
};

class LoginBrowserFactory {
 public:
  virtual ~LoginBrowserFactory() = default;
  virtual LoginBrowser* create(LoginBrowserSink* sink) = 0;
};

inline constexpr const char* kLoginBrowserFactoryIid = "org.algoide.LoginBrowserFactory/1.0";

}  // namespace alg::lc

Q_DECLARE_INTERFACE(alg::lc::LoginBrowserFactory, "org.algoide.LoginBrowserFactory/1.0")
