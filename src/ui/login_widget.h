#pragma once

#include <QString>
#include <QWidget>

#include "providers/leetcode/leetcode_session_types.h"

class QLabel;
class QPushButton;
class QVBoxLayout;

// WebEngine 登录控件（TDD 6.1.2 / 6.12.3）。
// 职责：只显示登录页（嵌入 SessionManager 的 WebEngine 视图）、登录状态与错误信息；
// 不直接操作 Cookie / 网络；通过信号把用户意图交给 Application 装配。
//
// 状态：未登录 [Connect LeetCode] / 登录中（内嵌网页）/
//       已登录 ✓ LeetCode Connected + Username + [Logout] / 会话失效 / 网络错误 + [Retry]。

namespace alg::ui {

class LoginWidget : public QWidget {
  Q_OBJECT

 public:
  explicit LoginWidget(QWidget* parent = nullptr);

  void attachWebView(QWidget* webView);
  void setLoginState(alg::lc::LoginState state);
  void setUsername(const QString& username);
  void showError(const QString& message);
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
