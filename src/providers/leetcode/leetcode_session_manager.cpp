#include "providers/leetcode/leetcode_session_manager.h"

#include <QNetworkCookie>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWebEngineCookieStore>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineSettings>
#include <QWebEngineView>
#include <QWidget>

#include <algorithm>

#include "infra/log_service.h"
#include "providers/leetcode/leetcode_client.h"
#include "providers/leetcode/leetcode_cookie.h"

namespace alg::lc {

namespace {

constexpr int kValidationDebounceMs = 800;

// 审计 C#13：登录页导航域名白名单——仅允许 leetcode.cn / leetcode.com（含子域）与
// about:/data: 内部页面；拒绝离开官方站点的导航（防钓鱼/离域跳转）。
// 注意：内嵌浏览器禁用了新窗口（JavascriptCanOpenWindows=false），第三方 OAuth
// 弹窗不会生效；如需第三方账号登录可放开对应域名（明示安全边界）。
class LoginPage : public QWebEnginePage {
 public:
  using QWebEnginePage::QWebEnginePage;

 protected:
  bool acceptNavigationRequest(const QUrl& url, NavigationType type, bool isMainFrame) override {
    if (!isMainFrame) return QWebEnginePage::acceptNavigationRequest(url, type, isMainFrame);
    const QString scheme = url.scheme();
    if (scheme == QLatin1String("about") || scheme == QLatin1String("data")) return true;
    const QString host = url.host();
    if (host.endsWith(QLatin1String("leetcode.cn")) ||
        host.endsWith(QLatin1String("leetcode.com"))) {
      return true;
    }
    LOG_WARN("[LeetCode] Navigation rejected (off-domain): {}", url.toString().toStdString());
    return false;
  }
};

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
  // 页面必须先于 Profile 销毁（QWebEngineProfile 析构时不允许存在存活页面）。
  if (view_) delete view_;
  // 容器未被 UI 接管时兜底释放；已嵌入 UI 时由 UI 父对象负责销毁。
  if (container_ && !container_->parent()) delete container_;
}

QWebEngineProfile* LeetCodeSessionManager::ensureWebEngine() {
  if (profile_ && view_ && container_) return profile_;

  // 无 storageName = OffTheRecord：Cookie 仅存内存，符合"明文 Cookie 只允许存在于内存"。
  // Profile 尚存但视图/容器已销毁时（防御兜底）复用现有 Profile，Cookie 不丢。
  if (!profile_) {
    profile_ = new QWebEngineProfile(this);
    profile_->setPersistentCookiesPolicy(QWebEngineProfile::NoPersistentCookies);
    profile_->setHttpCacheType(QWebEngineProfile::MemoryHttpCache);
    profile_->setHttpCacheMaximumSize(32 * 1024 * 1024);
    profile_->setSpellCheckEnabled(false);

    QWebEngineSettings* settings = profile_->settings();
    settings->setAttribute(QWebEngineSettings::PluginsEnabled, false);
    settings->setAttribute(QWebEngineSettings::ScrollAnimatorEnabled, false);
    settings->setAttribute(QWebEngineSettings::ErrorPageEnabled, false);
    settings->setAttribute(QWebEngineSettings::FullScreenSupportEnabled, false);
    settings->setAttribute(QWebEngineSettings::PlaybackRequiresUserGesture, true);
    settings->setAttribute(QWebEngineSettings::JavascriptCanOpenWindows, false);
    settings->setAttribute(QWebEngineSettings::DnsPrefetchEnabled, true);
    settings->setAttribute(QWebEngineSettings::Accelerated2dCanvasEnabled, true);
    settings->setAttribute(QWebEngineSettings::WebGLEnabled, true);

    QWebEngineCookieStore* store = profile_->cookieStore();
    connect(store, &QWebEngineCookieStore::cookieAdded, this,
            &LeetCodeSessionManager::onCookieAdded);
    connect(store, &QWebEngineCookieStore::cookieRemoved, this,
            &LeetCodeSessionManager::onCookieRemoved);
  }

  container_ = new QWidget;
  auto* layout = new QVBoxLayout(container_);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);
  view_ = new QWebEngineView(container_);
  // 关键：QWebEngineView 默认使用 defaultProfile（持久化），必须绑定自定义 Profile，
  // 否则页面 Cookie 落入默认存储，cookieAdded 事件永远收不到（登录判定失效）
  view_->setPage(new LoginPage(profile_, view_));  // 审计 C#13：导航域名白名单
  view_->setAttribute(Qt::WA_OpaquePaintEvent, true);
  layout->addWidget(view_, 1);
  LOG_INFO("[LeetCode] WebEngine created (off-the-record profile, tuned settings)");
  return profile_;
}

QWidget* LeetCodeSessionManager::webContainer() {
  if (!container_) ensureWebEngine();
  return container_;
}

QUrl LeetCodeSessionManager::siteUrl() const {
  return QUrl(siteBaseUrl(site_));
}

void LeetCodeSessionManager::startLogin() {
  ensureWebEngine();
  setState(LoginState::LoggingIn);
  const QUrl loginUrl(siteBaseUrl(site_) + QStringLiteral("/accounts/login/"));
  LOG_INFO("[LeetCode] Loading login page: {}", loginUrl.toString().toStdString());
  view_->show();
  view_->load(loginUrl);
}

void LeetCodeSessionManager::teardownWebEngine() {
  // 整体销毁内嵌浏览器：释放渲染/GPU 子进程内存（登录页不再需要）。
  // 销毁顺序：页面（随 view）→ 容器 → Profile；Profile 析构时不允许存在存活页面。
  // 会话 Cookie 已由 CookieStore 事件同步到内存列表 cookies_ 并注入 QNAM Jar，
  // 因此销毁 WebEngine 不影响已登录会话；下次登录由 ensureWebEngine 重建全新 Profile。
  if (view_) {
    delete view_;
    view_ = nullptr;
  }
  if (container_) {
    delete container_;  // 已嵌入 LoginWidget 布局时 QLayout 自动移除
    container_ = nullptr;
  }
  if (profile_) {
    delete profile_;
    profile_ = nullptr;
  }
  LOG_INFO("[LeetCode] WebEngine torn down (renderer process released)");
}

void LeetCodeSessionManager::logout() {
  if (profile_ && profile_->cookieStore()) profile_->cookieStore()->deleteAllCookies();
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

void LeetCodeSessionManager::onCookieAdded(const QNetworkCookie& cookie) {
  LeetCodeCookie converted = LeetCodeCookie::fromNetworkCookie(cookie);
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

void LeetCodeSessionManager::onCookieRemoved(const QNetworkCookie& cookie) {
  LeetCodeCookie converted = LeetCodeCookie::fromNetworkCookie(cookie);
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
  if (profile_ && profile_->cookieStore()) profile_->cookieStore()->deleteAllCookies();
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
