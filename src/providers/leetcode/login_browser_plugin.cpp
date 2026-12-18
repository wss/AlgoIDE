#include "providers/leetcode/login_browser_plugin.h"

#include <QNetworkCookie>
#include <QUrl>
#include <QVBoxLayout>
#include <QWebEngineCookieStore>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>
#include <QWebEngineSettings>
#include <QWebEngineView>
#include <QWidget>

#include "infra/log_service.h"

namespace alg::lc {

namespace {

QString loginPageTrimScript() {
  return QString::fromUtf8(R"JS(
(() => {
  if (window.__algoideLoginTrimInstalled) return;
  window.__algoideLoginTrimInstalled = true;

  const loginPathOk = () => location.pathname.includes('/accounts/login');
  let trimRuns = 0;
  const MAX_TRIM_RUNS = 3;

  const anchorTexts = [
    '输入手机号', '输入验证码', '验证码', '短信',
    '帐号密码登录', '已有美国站帐号', '扫码登录更便捷', '登录 / 注册'
  ];

  function textOf(el) {
    return (el.textContent || '').replace(/\s+/g, '');
  }

  function classText(el) {
    const cls = el.className;
    if (typeof cls === 'string') return cls.toLowerCase();
    if (cls && cls.baseVal) return String(cls.baseVal).toLowerCase();
    return '';
  }

  function isVisible(el) {
    if (!el) return false;
    const s = getComputedStyle(el);
    return s.display !== 'none' && s.visibility !== 'hidden' && parseFloat(s.opacity) > 0.01;
  }

  function isAnchor(el) {
    const ph = (el.getAttribute?.('placeholder') || '').replace(/\s+/g, '');
    if (/输入手机号|验证码|短信|密码/.test(ph)) return true;
    const t = textOf(el);
    return anchorTexts.some(a => t.includes(a.replace(/\s+/g, '')));
  }

  function countAnchorMatchesInSubtree(el) {
    let count = 0;
    for (const a of anchorTexts) {
      if (textOf(el).includes(a.replace(/\s+/g, ''))) count++;
    }
    if (el.querySelector?.('input[placeholder*="验证码" i], input[placeholder*="手机" i]')) count += 3;
    return count;
  }

  function locateCard() {
    const anchors = Array.from(document.querySelectorAll('input,button,a,div,span,section,form'))
      .filter(isAnchor);
    if (!anchors.length) return null;

    let best = null;
    let bestScore = -1;
    for (const anchor of anchors) {
      let node = anchor;
      while (node && node !== document.body) {
        const rect = node.getBoundingClientRect();
        const sizeOk = rect.width >= 280 && rect.width <= 680 && rect.height >= 240 && rect.height <= 980;
        if (sizeOk) {
          const matches = countAnchorMatchesInSubtree(node);
          const score = matches * 1000 - Math.abs(rect.width - 420) - Math.abs(rect.height - 680);
          if (score > bestScore) {
            best = node;
            bestScore = score;
          }
        }
        node = node.parentElement;
      }
    }
    return best;
  }

  function isLiveCaptcha(el) {
    if (!el || !isVisible(el)) return false;
    return !!el.querySelector?.(
      'iframe[src*="captcha" i], iframe[src*="geetest" i], iframe[src*="aliyun" i],'
      + 'canvas, [class*="nc-container" i], [class*="slider" i], [class*="geetest" i]');
  }

  function isCaptchaPopup(el) {
    if (!el || el.nodeType !== 1) return false;
    const idClass = ((el.id || '') + ' ' + classText(el)).toLowerCase();
    if (/captcha|geetest|aliyun|awsc|nc-container|nc_|nocaptcha|smarter/.test(idClass)) return true;
    if (el.tagName === 'IFRAME') {
      const src = (el.getAttribute('src') || '').toLowerCase();
      if (/captcha|geetest|aliyun|nocaptcha|awsc|verify|slide/.test(src)) return true;
    }
    const role = (el.getAttribute('role') || '').toLowerCase();
    if (role === 'dialog' || role === 'alertdialog') return isLiveCaptcha(el);
    return isLiveCaptcha(el);
  }

  function shouldHideBodyChild(el, card, rootChild) {
    if (el === rootChild) return false;
    if (card && (el.contains(card) || el === card)) return false;
    if (isCaptchaPopup(el)) return false;
    return true;
  }

  function dismissStaleMasks(card) {
    const selectors = '[class*="mask" i], [class*="overlay" i], [class*="modal" i], [class*="popup" i]';
    document.querySelectorAll(selectors).forEach(el => {
      if (card && card.contains(el)) return;
      if (!isVisible(el)) return;
      if (isLiveCaptcha(el)) return;
      const rect = el.getBoundingClientRect();
      const covers = rect.width >= window.innerWidth * 0.7 && rect.height >= window.innerHeight * 0.5;
      if (!covers) return;
      const hasInput = el.querySelector('input:not([type=hidden]), textarea');
      if (hasInput) return;
      el.style.display = 'none';
      el.style.pointerEvents = 'none';
    });
    document.querySelectorAll('body > div').forEach(el => {
      if (card && (el.contains(card) || el === card)) return;
      if (!isVisible(el)) return;
      if (isLiveCaptcha(el)) return;
      const rect = el.getBoundingClientRect();
      if (rect.width < window.innerWidth * 0.85 || rect.height < window.innerHeight * 0.85) return;
      if (el.querySelector('input:not([type=hidden]), textarea, iframe, canvas')) return;
      el.style.display = 'none';
      el.style.pointerEvents = 'none';
    });
  }

  function ensureLoginInteractive(card) {
    if (!card) return;
    card.style.pointerEvents = 'auto';
    card.style.position = 'relative';
    card.style.zIndex = '2';
    card.querySelectorAll('input, textarea, button, a, label, [role="button"], [contenteditable="true"]')
      .forEach(el => {
        el.style.pointerEvents = 'auto';
        let p = el.parentElement;
        while (p && p !== card) {
          if (getComputedStyle(p).pointerEvents === 'none') p.style.pointerEvents = 'auto';
          p = p.parentElement;
        }
      });
  }

  function injectChromeCss() {
    if (document.getElementById('algoide-login-chrome-css')) return;
    const style = document.createElement('style');
    style.id = 'algoide-login-chrome-css';
    style.textContent = 'header, footer, nav[role="navigation"] { display: none !important; }';
    document.head.appendChild(style);
  }

  function applyTrim() {
    if (!loginPathOk()) return;
    if (trimRuns >= MAX_TRIM_RUNS) return;

    const card = locateCard();
    if (!card) return;
    trimRuns++;

    injectChromeCss();
    dismissStaleMasks(card);

    const rootChild = Array.from(document.body.children).find(el => el.contains(card)) || card;
    Array.from(document.body.children).forEach(el => {
      if (shouldHideBodyChild(el, card, rootChild)) el.style.display = 'none';
    });

    document.documentElement.style.overflow = 'auto';
    document.body.style.overflow = 'auto';
    document.body.style.margin = '0';
    document.body.style.background = '#111315';
    document.body.style.minHeight = '100vh';
    document.body.style.pointerEvents = 'auto';

    rootChild.style.display = 'flex';
    rootChild.style.alignItems = 'flex-start';
    rootChild.style.justifyContent = 'center';
    rootChild.style.minHeight = '100vh';
    rootChild.style.width = '100%';
    rootChild.style.padding = '16px';
    rootChild.style.boxSizing = 'border-box';
    rootChild.style.background = '#111315';
    rootChild.style.pointerEvents = 'auto';

    card.style.margin = '0 auto';
    card.style.maxWidth = '440px';
    card.style.width = '100%';
    card.style.transform = 'none';

    ensureLoginInteractive(card);
    dismissStaleMasks(card);
  }

  function onUserInteract() {
    const card = locateCard();
    dismissStaleMasks(card);
    ensureLoginInteractive(card);
  }

  let trimTimer = null;
  const scheduleTrim = () => {
    if (trimRuns >= MAX_TRIM_RUNS) return;
    clearTimeout(trimTimer);
    trimTimer = setTimeout(applyTrim, 500);
  };

  applyTrim();
  setTimeout(applyTrim, 800);

  const observer = new MutationObserver((mutations) => {
    for (const m of mutations) {
      if (m.target !== document.body) continue;
      for (const n of m.addedNodes) {
        if (n.nodeType !== 1) continue;
        const idClass = classText(n);
        if (/captcha|mask|overlay|modal|popup|geetest|aliyun/.test(idClass)) {
          scheduleTrim();
          return;
        }
      }
    }
  });
  observer.observe(document.body, { childList: true, subtree: false });

  document.addEventListener('focusin', onUserInteract, true);
  document.addEventListener('mousedown', onUserInteract, true);
  window.addEventListener('resize', scheduleTrim, { passive: true });
})();
)JS");
}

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

}  // namespace

WebEngineLoginBrowser::WebEngineLoginBrowser(LoginBrowserSink* sink) : sink_(sink) {
  // 无 storageName = OffTheRecord：Cookie 仅存内存，不写浏览器持久存储。
  profile_ = new QWebEngineProfile;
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
  settings->setAttribute(QWebEngineSettings::DnsPrefetchEnabled, false);
  settings->setAttribute(QWebEngineSettings::Accelerated2dCanvasEnabled, false);
  settings->setAttribute(QWebEngineSettings::WebGLEnabled, false);

  QWebEngineScript script;
  script.setName(QStringLiteral("algoide_login_trim"));
  script.setInjectionPoint(QWebEngineScript::DocumentReady);
  script.setRunsOnSubFrames(false);
  script.setWorldId(QWebEngineScript::MainWorld);
  script.setSourceCode(loginPageTrimScript());
  profile_->scripts()->insert(script);

  container_ = new QWidget;
  auto* layout = new QVBoxLayout(container_);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);
  view_ = new QWebEngineView(container_);
  view_->setPage(new LoginPage(profile_, view_));
  view_->setAttribute(Qt::WA_OpaquePaintEvent, true);
  view_->setZoomFactor(1.0);
  layout->addWidget(view_, 1);

  QWebEngineCookieStore* store = profile_->cookieStore();
  QObject::connect(store, &QWebEngineCookieStore::cookieAdded, profile_,
                   [this](const QNetworkCookie& cookie) {
                     if (sink_) sink_->onCookieAdded(LeetCodeCookie::fromNetworkCookie(cookie));
                   });
  QObject::connect(store, &QWebEngineCookieStore::cookieRemoved, profile_,
                   [this](const QNetworkCookie& cookie) {
                     if (sink_) sink_->onCookieRemoved(LeetCodeCookie::fromNetworkCookie(cookie));
                   });
  LOG_INFO("[LeetCode] WebEngine plugin created (off-the-record profile)");
}

WebEngineLoginBrowser::~WebEngineLoginBrowser() {
  // 页面必须先于 Profile 销毁；容器被 LoginWidget 接管时也可安全移除。
  if (view_) delete view_;
  view_ = nullptr;
  if (container_) delete container_;
  container_ = nullptr;
  delete profile_;
  profile_ = nullptr;
  LOG_INFO("[LeetCode] WebEngine browser torn down");
}

QWidget* WebEngineLoginBrowser::container() {
  return container_;
}

void WebEngineLoginBrowser::load(const QUrl& url) {
  view_->show();
  view_->load(url);
}

void WebEngineLoginBrowser::clearCookies() {
  if (profile_ && profile_->cookieStore()) profile_->cookieStore()->deleteAllCookies();
}

LoginBrowser* LoginBrowserPlugin::create(LoginBrowserSink* sink) {
  return new WebEngineLoginBrowser(sink);
}

}  // namespace alg::lc
