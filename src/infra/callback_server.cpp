#include "infra/callback_server.h"

#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrlQuery>

#include "infra/log_service.h"

namespace alg {

namespace {
constexpr int kMaxRequestBytes = 64 * 1024;
constexpr const char* kRedactedPath = "/cb/<redacted>";
}  // namespace

CallbackServer::CallbackServer(int ttlMs, QObject* parent) : QObject(parent), ttlMs_(ttlMs) {}

CallbackServer::~CallbackServer() {
  if (currentSocket_) currentSocket_->deleteLater();
}

bool CallbackServer::start() {
  if (server_ && server_->isListening()) return true;
  if (!server_) {
    server_ = new QTcpServer(this);
    connect(server_, &QTcpServer::newConnection, this, &CallbackServer::onNewConnection);
  }
  token_ = generateToken();
  if (!server_->listen(QHostAddress::LocalHost, 0)) {
    LOG_ERROR("callback server listen failed: {}", server_->errorString().toStdString());
    token_.clear();
    return false;
  }
  if (!ttlTimer_) {
    ttlTimer_ = new QTimer(this);
    ttlTimer_->setSingleShot(true);
    connect(ttlTimer_, &QTimer::timeout, this, [this] {
      if (token_.isEmpty()) return;
      LOG_WARN("callback token expired");
      emit expired();
      stop();
    });
  }
  ttlTimer_->start(ttlMs_);
  LOG_INFO("callback server listening on 127.0.0.1:{}", port());
  return true;
}

void CallbackServer::stop() {
  if (ttlTimer_) ttlTimer_->stop();
  if (server_ && server_->isListening()) server_->close();
  if (QTcpSocket* socket = currentSocket_) {
    currentSocket_ = nullptr;  // abort() 会同步触发 disconnected，先解除引用
    socket->abort();
    socket->deleteLater();
  }
  token_.clear();
  LOG_INFO("callback server stopped");
}

bool CallbackServer::isRunning() const {
  return server_ && server_->isListening() && !token_.isEmpty();
}

int CallbackServer::port() const {
  return server_ ? server_->serverPort() : 0;
}

QString CallbackServer::callbackPath() const {
  return QStringLiteral("/cb/") + token_;
}

QUrl CallbackServer::bridgeUrl() const {
  return QUrl(QStringLiteral("http://127.0.0.1:%1/").arg(port()));
}

void CallbackServer::onNewConnection() {
  if (currentSocket_) return;
  currentSocket_ = server_->nextPendingConnection();
  if (!currentSocket_) return;
  server_->pauseAccepting();
  buffer_.clear();
  connect(currentSocket_, &QTcpSocket::readyRead, this, &CallbackServer::onReadyRead);
  connect(currentSocket_, &QTcpSocket::disconnected, this, [this] {
    if (!currentSocket_) return;
    currentSocket_->deleteLater();
    currentSocket_ = nullptr;
    if (server_->isListening() && !token_.isEmpty()) server_->resumeAccepting();
  });
}

void CallbackServer::onReadyRead() {
  auto* socket = qobject_cast<QTcpSocket*>(sender());
  if (!socket || socket != currentSocket_) return;
  buffer_.append(socket->readAll());
  if (buffer_.size() > kMaxRequestBytes) {
    respond(socket, 413, "Request Too Large");
    return;
  }
  const int headerEnd = buffer_.indexOf("\r\n\r\n");
  if (headerEnd < 0) return;  // 等完整头部

  const QByteArray head = buffer_.left(headerEnd);
  const QList<QByteArray> lines = head.split('\n');
  if (lines.isEmpty()) {
    respond(socket, 400, "Bad Request");
    return;
  }
  const QList<QByteArray> requestLine = lines.at(0).trimmed().split(' ');
  if (requestLine.size() < 3) {
    respond(socket, 400, "Bad Request");
    return;
  }
  const QByteArray method = requestLine.at(0);
  const QByteArray path = requestLine.at(1);
  QByteArray host;
  QByteArray contentType;
  int contentLength = 0;
  for (int i = 1; i < lines.size(); ++i) {
    const QByteArray line = lines.at(i).trimmed();
    if (line.startsWith("Host:"))
      host = line.mid(5).trimmed();
    else if (line.startsWith("Content-Type:"))
      contentType = line.mid(13).trimmed().toLower();
    else if (line.startsWith("Content-Length:"))
      contentLength = line.mid(15).trimmed().toInt();
  }

  const int bodyStart = headerEnd + 4;
  if (contentLength > 0 && buffer_.size() < bodyStart + contentLength) return;  // 等完整 body
  const QByteArray body = contentLength > 0 ? buffer_.mid(bodyStart, contentLength) : QByteArray();
  handleRequest(socket, method, path, host, contentType, body);
}

void CallbackServer::handleRequest(QTcpSocket* socket, const QByteArray& method,
                                   const QByteArray& path, const QByteArray& host,
                                   const QByteArray& contentType, const QByteArray& body) {
  const QByteArray expectedHost = QStringLiteral("127.0.0.1:%1").arg(port()).toUtf8();
  const bool hostOk = host == expectedHost;

  if (method == "GET" && path == "/") {
    respond(socket, 200, bridgeHtml(callbackPath()).toUtf8());
    return;
  }
  if (method == "POST" && hostOk && !token_.isEmpty() && path == callbackPath().toUtf8()) {
    const QByteArray cookie = extractCookie(body, contentType);
    if (cookie.isEmpty()) {
      respond(socket, 400, "Bad Request");
      return;
    }
    LOG_INFO("callback accepted host={} cookie_bytes={}", host.toStdString(), cookie.size());
    emit callbackReceived(cookie);
    invalidateToken();
    respond(socket, 200, "OK");
    return;
  }

  const QByteArray logPath = path.startsWith("/cb/") ? QByteArray(kRedactedPath) : path;
  LOG_WARN("callback rejected path={} host_ok={}", logPath.toStdString(), hostOk);
  respond(socket, 404, "Not Found");
}

void CallbackServer::respond(QTcpSocket* socket, int status, const QByteArray& body) {
  const char* reason = status == 200   ? "OK"
                       : status == 400 ? "Bad Request"
                       : status == 404 ? "Not Found"
                       : status == 413 ? "Request Too Large"
                                       : "Error";
  const QByteArray response = "HTTP/1.1 " + QByteArray::number(status) + " " + reason +
                              "\r\nContent-Type: text/html; charset=utf-8\r\n"
                              "Cache-Control: no-store\r\nContent-Length: " +
                              QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" +
                              body;
  disconnect(socket, &QTcpSocket::readyRead, this, &CallbackServer::onReadyRead);
  if (socket->state() == QAbstractSocket::ConnectedState) {
    socket->write(response);
    socket->flush();
  }
  // 保持 socket 存活到远端关闭，确保响应数据送达（TDD 6.1.1）。
  socket->disconnectFromHost();
}

void CallbackServer::invalidateToken() {
  token_.clear();
  if (ttlTimer_) ttlTimer_->stop();
  if (server_ && server_->isListening()) server_->close();
}

QString CallbackServer::generateToken() {
  QString hex;
  hex.reserve(64);
  QRandomGenerator* rng = QRandomGenerator::system();
  for (int i = 0; i < 8; ++i) hex += QString::number(rng->generate(), 16).rightJustified(8, '0');
  return hex;
}

QByteArray CallbackServer::extractCookie(const QByteArray& body, const QByteArray& contentType) {
  QByteArray cookie;
  if (contentType.contains("application/x-www-form-urlencoded")) {
    const QUrlQuery query(QString::fromUtf8(body));
    cookie = query.queryItemValue(QStringLiteral("cookie")).toUtf8();
  } else if (contentType.contains("application/json")) {
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
    if (pe.error == QJsonParseError::NoError)
      cookie = doc.object().value("cookie").toString().toUtf8();
  } else {
    cookie = body.trimmed();
  }
  return cookie;
}

QString CallbackServer::bridgeHtml(const QString& callbackPath) {
  return QStringLiteral(
             "<!doctype html><html lang=\"zh-CN\"><meta charset=\"utf-8\">"
             "<title>AlgoIDE 登录</title>"
             "<body style=\"font-family:system-ui,sans-serif;max-width:640px;"
             "margin:48px auto;line-height:1.7\">"
             "<h2>AlgoIDE 登录（本地桥）</h2>"
             "<p>把题库登录 Cookie 粘贴回来，AlgoIDE 只会用它访问题库接口，"
             "并加密保存在本机。</p>"
             "<p><a href=\"https://leetcode.cn\" target=\"_blank\" "
             "style=\"display:inline-block;padding:8px 16px;background:#4FC3F7;"
             "color:#1E1E1E;text-decoration:none;border-radius:4px;font-weight:600\">"
             "打开 LeetCode 官网并登录（新标签页）</a></p>"
             "<ol><li>打开 <b>https://leetcode.cn</b> 并登录；</li>"
             "<li>按 F12 打开开发者工具 → Application → Cookies，复制 Cookie "
             "原始字符串（形如 <code>LEETCODE_SESSION=...; csrftoken=...</code>）；</li>"
             "<li>粘贴到下方并提交，或回到 AlgoIDE 手动粘贴。</li></ol>"
             "<p style=\"color:#999\">安全说明：Cookie 只通过本机回环 127.0.0.1 "
             "发送给 AlgoIDE，不会上传到任何第三方。</p>"
             "<form method=\"post\" action=\"%1\">"
             "<textarea name=\"cookie\" rows=\"8\" "
             "style=\"width:100%;box-sizing:border-box\"></textarea><br>"
             "<button type=\"submit\">提交到 AlgoIDE</button></form>"
             "<p style=\"color:#999\">此页面由 AlgoIDE 提供，验证链接一次性有效"
             "（10 分钟）。</p>"
             "</body></html>")
      .arg(callbackPath);
}

}  // namespace alg
