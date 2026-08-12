#pragma once

#include <QObject>
#include <QString>
#include <QUrl>

namespace alg {

class CallbackServer;
class SessionManager;
class IProblemProvider;

// 登录流程状态机（TDD 6.1 / 6.12.2 core/session_import）：
// 通道 A：起本地回调 → 开桥页面 → 收回调 → userStatus 校验 → 交 SessionManager；
// 通道 B：手动粘贴 Cookie，同样走 userStatus 校验。
class SessionImport : public QObject {
  Q_OBJECT

 public:
  SessionImport(CallbackServer* server, SessionManager* manager, IProblemProvider* provider,
                QObject* parent = nullptr);

  // 通道 A：启动回调服务器并请求打开本地桥页面。返回是否已启动。
  bool start();
  // 通道 B：手动粘贴导入。
  void importRaw(const QString& rawCookie);
  void cancel();
  bool isRunning() const { return running_; }

 signals:
  // 请求外部打开本地桥页面（Application 用 QDesktopServices 打开）。
  void browserRequested(const QUrl& url);
  void finished(bool ok, const QString& error);

 private:
  void handleCallback(const QByteArray& cookie);
  void validateAndCommit(const QByteArray& cookie);
  void finish(bool ok, const QString& error);

  CallbackServer* server_ = nullptr;
  SessionManager* manager_ = nullptr;
  IProblemProvider* provider_ = nullptr;
  bool running_ = false;
};

}  // namespace alg
