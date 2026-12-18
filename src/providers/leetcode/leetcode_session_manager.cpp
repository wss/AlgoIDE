#include "providers/leetcode/leetcode_session_manager.h"

#include <QCoreApplication>
#include <QDir>
#include <QJsonObject>
#include <QPluginLoader>
#include <QTimer>
#include <QUrl>

#include <algorithm>

#include "infra/log_service.h"
#include "providers/leetcode/leetcode_client.h"
#include "providers/leetcode/leetcode_cookie.h"

namespace alg::lc {

namespace {

constexpr int kValidationDebounceMs = 800;

QString errorReason(err::Code code) {
  switch (code) {
    case err::Code::LoginNotCompleted:
      return QStringLiteral("LOGIN_NOT_COMPLETED：网页登录尚未完成或未检测到会话 Cookie");
    case err::Code::AuthenticationFailed:
      return QStringLiteral("AUTHENTICATION_FAILED：携带 Cookie 但 LeetCode 未认证当前会话");
    case err::Code::SessionExpired:
      return QStringLiteral("SESSION_EXPIRED：登录已过期，请重新登录");
    case err::Code::Network:
      return QStringLiteral("NETWORK_ERROR：无法连接 LeetCode，请检查网络后重试");
    case err::Code::LeetCodeUnavailable:
      return QStringLiteral("LEETCODE_UNAVAILABLE：LeetCode 服务暂不可用，请稍后重试");
    case err::Code::InvalidResponse:
      return QStringLiteral("INVALID_RESPONSE：LeetCode 返回了无法解析的响应");
    case err::Code::CookieError:
      return QStringLiteral("COOKIE_ERROR：会话 Cookie 转换或注入失败");
    default:
      return QStringLiteral("UNKNOWN_ERROR");
  }
}

}  // namespace

LeetCodeSessionManager::LeetCodeSessionManager(LeetCodeClient* client, SecureStorage* storage,
                                               SqliteStore* store, QObject* parent)
    : QObject(parent), client_(client), store_(storage, store) {
  debounceTimer_ = new QTimer(this);
  debounceTimer_->setSingleShot(true);
  debounceTimer_->setInterval(kValidationDebounceMs);
  connect(debounceTimer_, &QTimer::timeout, this, &LeetCodeSessionManager::runValidation);
  if (client_) {
    connect(client_, &LeetCodeClient::validationFinished, this,
            &LeetCodeSessionManager::onValidationFinished);
  }
}

LeetCodeSessionManager::~LeetCodeSessionManager() {
  teardownWebEngine();
  // Qt WebEngine 首次使用后不在运行期卸载 DLL，避免 Chromium 全局状态生命周期问题。
  delete browserLoader_;
  browserLoader_ = nullptr;
}

bool LeetCodeSessionManager::ensureWebEngine() {
  if (browser_) return true;

  const QString path =
      browserPluginPath_.isEmpty()
          ? QDir(QCoreApplication::applicationDirPath())
                .filePath(QStringLiteral("plugins/login/algoide_login_browser.dll"))
          : browserPluginPath_;
  auto* loader = new QPluginLoader(path);
  QObject* instance = loader->instance();
  if (!instance) {
    LOG_WARN("[LeetCode] Login browser plugin load failed: {}",
             loader->errorString().toStdString());
    delete loader;
    return false;
  }
  const QString iid = loader->metaData().value(QLatin1String("IID")).toString();
  auto* factory = qobject_cast<LoginBrowserFactory*>(instance);
  if (!factory || iid != QLatin1String(kLoginBrowserFactoryIid)) {
    LOG_WARN("[LeetCode] Login browser plugin IID/interface mismatch: {}", path.toStdString());
    loader->unload();
    delete loader;
    return false;
  }

  browser_ = factory->create(this);
  if (!browser_) {
    LOG_WARN("[LeetCode] Login browser plugin factory returned null");
    loader->unload();
    delete loader;
    return false;
  }
  browserLoader_ = loader;
  LOG_INFO("[LeetCode] Login browser plugin loaded: {}", path.toStdString());
  return true;
}

QWidget* LeetCodeSessionManager::webContainer() {
  return ensureWebEngine() ? browser_->container() : nullptr;
}

QUrl LeetCodeSessionManager::siteUrl() const {
  return QUrl(siteBaseUrl(site_));
}

void LeetCodeSessionManager::startLogin() {
  if (!ensureWebEngine()) {
    emit loginFailed(QStringLiteral(
        "LOGIN_MODULE_UNAVAILABLE：登录模块不可用，请检查安装包中的 plugins/login 后重试"));
    return;
  }
  setState(LoginState::LoggingIn);
  const QUrl loginUrl(siteBaseUrl(site_) + QStringLiteral("/accounts/login/"));
  LOG_INFO("[LeetCode] Loading login page: {}", loginUrl.toString().toStdString());
  browser_->load(loginUrl);
}

void LeetCodeSessionManager::teardownWebEngine() {
  // 销毁页面/Profile 释放渲染进程；插件 DLL 保持加载，下次登录直接重建浏览器对象。
  // Cookie 已同步到内存列表并注入 QNAM Jar，销毁视图不影响后续 API 会话。
  delete browser_;
  browser_ = nullptr;
  LOG_INFO("[LeetCode] WebEngine browser object released");
}

void LeetCodeSessionManager::logout() {
  if (browser_) browser_->clearCookies();
  cookies_.clear();
  username_.clear();
  userSlug_.clear();
  avatarUrl_.clear();
  validationInFlight_ = false;
  debounceTimer_->stop();
  store_.clear();
  if (client_) client_->clearSession();
  teardownWebEngine();
  setState(LoginState::NotLoggedIn);
  LOG_INFO("[LeetCode] Session cleared (webengine + memory + qnam + storage)");
}

void LeetCodeSessionManager::restore() {
  if (!store_.isEnabled()) return;
  const QList<LeetCodeCookie> restored = store_.load();
  if (restored.isEmpty()) return;
  restoring_ = true;
  LOG_INFO("[LeetCode] Restored {} cookies from secure storage", restored.size());
  updateCookies(restored);
}

void LeetCodeSessionManager::handleSessionExpired() {
  expireSession();
}

void LeetCodeSessionManager::refreshSession() {
  if (cookiesForUrl(cookies_, siteUrl()).isEmpty()) {
    emit loginFailed(errorReason(err::Code::LoginNotCompleted));
    return;
  }
  runValidation();
}

void LeetCodeSessionManager::updateCookies(const QList<LeetCodeCookie>& cookies) {
  cookies_ = cookies;
  updateClientCookies();
  scheduleValidation();
}

void LeetCodeSessionManager::onCookieAdded(const LeetCodeCookie& cookie) {
  LeetCodeCookie converted = cookie;
  if (converted.domain.isEmpty()) converted.domain = siteUrl().host();
  if (converted.name.isEmpty() || !converted.appliesTo(siteUrl())) return;

  QList<LeetCodeCookie> updated = cookies_;
  updated.erase(std::remove_if(updated.begin(), updated.end(),
                               [&](const LeetCodeCookie& existing) {
                                 return cookieKey(existing) == cookieKey(converted);
                               }),
                updated.end());
  updated.append(converted);
  LOG_INFO("[LeetCode] Cookie changed: {}", converted.redactedDescription().toStdString());
  updateCookies(updated);
}

void LeetCodeSessionManager::onCookieRemoved(const LeetCodeCookie& cookie) {
  LeetCodeCookie converted = cookie;
  if (converted.domain.isEmpty()) converted.domain = siteUrl().host();
  if (converted.name.isEmpty()) return;

  QList<LeetCodeCookie> updated = cookies_;
  updated.erase(std::remove_if(updated.begin(), updated.end(),
                               [&](const LeetCodeCookie& existing) {
                                 return cookieKey(existing) == cookieKey(converted);
                               }),
                updated.end());
  LOG_INFO("[LeetCode] Cookie removed: {}", converted.redactedDescription().toStdString());
  updateCookies(updated);
}

void LeetCodeSessionManager::scheduleValidation() {
  if (cookiesForUrl(cookies_, siteUrl()).isEmpty()) {
    // Cookie 清空也可能触发校验，用于把“外部删 Cookie”收敛为会话失效。
    debounceTimer_->start();
    return;
  }
  debounceTimer_->start();
}

void LeetCodeSessionManager::runValidation() {
  if (validationInFlight_ || !client_) return;
  updateClientCookies();

  if (cookiesForUrl(cookies_, siteUrl()).isEmpty()) {
    if (state_ == LoginState::LoggedIn || restoring_) {
      expireSession();
      LOG_WARN("[LeetCode] Session cookies removed unexpectedly");
    }
    return;
  }

  validationInFlight_ = true;
  LOG_INFO("[LeetCode] Authentication request started");
  client_->validateSession();
}

void LeetCodeSessionManager::onValidationFinished(const AuthResult& result) {
  validationInFlight_ = false;
  const bool wasLoggedIn = (state_ == LoginState::LoggedIn);
  const bool duringRestore = restoring_;

  if (result.errorCode != err::Code::Ok) {
    if (result.errorCode == err::Code::Network) {
      if (duringRestore) {
        // 网络不可达：保留本地登录态（AC-02 会话过期除外），不打扰用户；
        // 审计 C#9：回显上次落库用户名 + 离线标记（口径明确，不再静默不显示）
        restoring_ = false;
        LOG_WARN("[LeetCode] Startup validation: network unreachable, keeping local state");
        emit restoredOffline(store_.username());
        return;
      }
      setState(LoginState::NetworkError);
      emit networkError(errorReason(err::Code::Network));
      return;
    }
    if (result.errorCode == err::Code::SessionExpired) {
      if (wasLoggedIn || duringRestore) {
        expireSession();
      } else {
        emit loginFailed(errorReason(err::Code::SessionExpired));
      }
      restoring_ = false;
      return;
    }
    if (result.errorCode == err::Code::LoginNotCompleted) {
      if (wasLoggedIn || duringRestore) expireSession();
      restoring_ = false;
      return;  // 登录中保持 LoggingIn，不打扰用户
    }
    if (wasLoggedIn || duringRestore) {
      expireSession();
    } else {
      emit loginFailed(errorReason(result.errorCode));
    }
    restoring_ = false;
    return;
  }

  if (result.signedIn) {
    username_ = result.username;
    userSlug_ = result.userSlug;
    avatarUrl_ = result.avatarUrl;
    const bool firstSuccess = !wasLoggedIn;
    if (firstSuccess) {
      setState(LoginState::LoggedIn);
      teardownWebEngine();
      emit loginSucceeded();
    } else {
      emit stateChanged(LoginState::LoggedIn);
    }
    emit userInfoChanged(username_, avatarUrl_, userSlug_);
    if (!duringRestore) persist();  // 登录/刷新成功即落库；恢复路径数据未变不重写
    restoring_ = false;
    LOG_INFO("[LeetCode] Authentication succeeded (username={})", username_.toStdString());
    return;
  }

  // isSignedIn=false：Cookie 存在但未认证
  // 登录中（LoggingIn）静默：用户尚未完成网页登录，csrftoken 等 Cookie 到达即触发校验，
  // 不应打扰登录页（与 LoginNotCompleted 的静默语义一致）
  if (wasLoggedIn || duringRestore) {
    expireSession();
  } else if (state_ != LoginState::LoggingIn) {
    emit loginFailed(errorReason(err::Code::AuthenticationFailed));
  }
  restoring_ = false;
}

void LeetCodeSessionManager::expireSession() {
  // 全清：WebEngine Cookie + 内存 + QNAM Jar + 加密存储（401/403 或校验判废）
  if (browser_) browser_->clearCookies();
  cookies_.clear();
  username_.clear();
  userSlug_.clear();
  avatarUrl_.clear();
  validationInFlight_ = false;
  debounceTimer_->stop();
  store_.clear();
  if (client_) client_->clearSession();
  teardownWebEngine();
  setState(LoginState::SessionExpired);
  emit sessionExpired();
  LOG_WARN("[LeetCode] Session expired, credentials cleared");
}

void LeetCodeSessionManager::persist() {
  if (!store_.isEnabled() || cookies_.isEmpty()) return;
  if (!store_.save(cookies_, username_)) {
    // 序列化/加密/写库失败：本次会话仍有效，但重启后需重新登录
    LOG_WARN("[LeetCode] Session persist failed");
    emit loginFailed(errorReason(err::Code::CookieError));
  }
}

void LeetCodeSessionManager::setState(LoginState state) {
  state_ = state;
  emit stateChanged(state_);
  emit loginStateChanged(state_ == LoginState::LoggedIn);
}

void LeetCodeSessionManager::updateClientCookies() {
  if (client_) client_->applyCookies(cookiesForUrl(cookies_, siteUrl()));
}

}  // namespace alg::lc
