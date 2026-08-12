#include "core/session_import.h"

#include <QFutureWatcher>

#include "common/session.h"
#include "core/problem_provider.h"
#include "core/session_manager.h"
#include "infra/callback_server.h"

namespace alg {

SessionImport::SessionImport(CallbackServer* server, SessionManager* manager,
                             IProblemProvider* provider, QObject* parent)
    : QObject(parent), server_(server), manager_(manager), provider_(provider) {
  if (!server_) return;
  connect(server_, &CallbackServer::callbackReceived, this, &SessionImport::handleCallback);
  connect(server_, &CallbackServer::expired, this, [this] {
    if (running_) finish(false, QStringLiteral("等待回调超时，请重试"));
  });
}

bool SessionImport::start() {
  if (running_) return false;
  if (!server_ || !manager_ || !provider_) {
    emit finished(false, QStringLiteral("登录组件未装配"));
    return false;
  }
  if (!server_->start()) {
    emit finished(false, QStringLiteral("无法启动本地回调服务器"));
    return false;
  }
  running_ = true;
  emit browserRequested(server_->bridgeUrl());
  return true;
}

void SessionImport::importRaw(const QString& rawCookie) {
  if (running_) return;
  if (!manager_ || !provider_) {
    emit finished(false, QStringLiteral("登录组件未装配"));
    return;
  }
  running_ = true;  // 手动导入为一次性流程，finish() 依赖 running_ 置位
  validateAndCommit(rawCookie.toUtf8());
}

void SessionImport::cancel() {
  if (!running_) return;
  if (server_) server_->stop();
  finish(false, QStringLiteral("已取消"));
}

void SessionImport::handleCallback(const QByteArray& cookie) {
  if (!running_) return;
  // 服务器已在 handleRequest 中消费 token 并停止监听（一次性）；
  // 这里不再 stop，避免 abort 掉尚未送达客户端的响应 socket。
  validateAndCommit(cookie);
}

void SessionImport::validateAndCommit(const QByteArray& cookie) {
  QString error;
  if (!manager_->setPendingCookie(cookie, &error)) {
    emit finished(false, error);
    return;
  }

  auto* watcher = new QFutureWatcher<Session>(this);
  connect(watcher, &QFutureWatcher<Session>::finished, this, [this, watcher]() {
    const Session session = watcher->result();
    watcher->deleteLater();
    if (!session.valid) {
      manager_->discardPending();
      finish(false, QStringLiteral("登录态校验失败：Cookie 无效或已过期"));
      return;
    }
    QString error;
    if (!manager_->commitPending(session.username, &error)) {
      manager_->discardPending();
      finish(false, error);
      return;
    }
    finish(true, QString());
  });
  watcher->setFuture(provider_->validateSession());
}

void SessionImport::finish(bool ok, const QString& error) {
  if (!running_) return;
  running_ = false;
  emit finished(ok, error);
}

}  // namespace alg
