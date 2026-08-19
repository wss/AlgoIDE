#pragma once

#include <QString>
#include <QWidget>

#include "providers/leetcode/leetcode_session_types.h"

class QLabel;
class QPushButton;
class QVBoxLayout;

// WebEngine 登录控件（TDD 6.1.2）：默认内嵌浏览器打开 LeetCode；
// 打开窗口即进入登录流程；已登录则展示用户信息与退出。

namespace alg::ui {

class LoginWidget : public QWidget {
  Q_OBJECT

 public:
  explicit LoginWidget(QWidget* parent = nullptr);

  void attachWebView(QWidget* webView);
  void setLoginState(alg::lc::LoginState state);
  void setUsername(const QString& username);
  void showError(const QString& message);
  void refreshTheme();
  QString username() const { return username_; }

 public slots:
  void open();

 signals:
  void connectRequested();
  void logoutRequested();
  void retryRequested();

 private:
  void updateUi();

  alg::lc::LoginState state_ = alg::lc::LoginState::NotLoggedIn;
  QString username_;
  QString error_;

  QLabel* stateLabel_ = nullptr;
  QLabel* usernameLabel_ = nullptr;
  QLabel* errorLabel_ = nullptr;
  QPushButton* connectButton_ = nullptr;
  QPushButton* logoutButton_ = nullptr;
  QPushButton* retryButton_ = nullptr;
  QWidget* webContainer_ = nullptr;
  QVBoxLayout* webLayout_ = nullptr;
};

}  // namespace alg::ui
