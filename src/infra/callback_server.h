#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QUrl>

class QTcpServer;
class QTcpSocket;
class QTimer;

namespace alg {

// 本地单次回调服务器（TDD 6.1.1 安全基线）：
// - 仅绑定 127.0.0.1 字面量 + 随机端口；
// - /cb/<64hex> 一次性 token（32 字节 CSPRNG），TTL 10 分钟；
// - Host 头必须等于 127.0.0.1:<port>，任一项不满足返回 404 且无副作用；
// - 响应一律 Cache-Control: no-store；token 与 Cookie 不落日志。
class CallbackServer : public QObject {
  Q_OBJECT

 public:
  explicit CallbackServer(int ttlMs = 600000, QObject* parent = nullptr);
  ~CallbackServer() override;

  bool start();
  void stop();

  bool isRunning() const;
  int port() const;
  QString tokenHex() const { return token_; }
  QString callbackPath() const;
  QUrl bridgeUrl() const;

 signals:
  // 校验通过后携带 Cookie 原文（调用方负责脱敏与落库）。
  void callbackReceived(const QByteArray& cookie);
  // token TTL 到期且未被使用。
  void expired();

 private:
  void onNewConnection();
  void onReadyRead();
  void handleRequest(QTcpSocket* socket, const QByteArray& method, const QByteArray& path,
                     const QByteArray& host, const QByteArray& contentType, const QByteArray& body);
  void respond(QTcpSocket* socket, int status, const QByteArray& body);
  void invalidateToken();
  static QString generateToken();
  static QByteArray extractCookie(const QByteArray& body, const QByteArray& contentType);
  static QString bridgeHtml(const QString& callbackPath);

  QTcpServer* server_ = nullptr;
  QTimer* ttlTimer_ = nullptr;
  QTcpSocket* currentSocket_ = nullptr;
  QByteArray buffer_;
  QString token_;
  int ttlMs_ = 600000;
};

}  // namespace alg
