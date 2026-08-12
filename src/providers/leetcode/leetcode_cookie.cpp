#include "providers/leetcode/leetcode_cookie.h"

#include <QNetworkCookie>

namespace alg::lc {

namespace {

bool domainMatches(const QString& cookieDomain, const QString& host) {
  QString domain = cookieDomain.toLower();
  if (domain.startsWith(QLatin1Char('.'))) domain = domain.mid(1);
  const QString h = host.toLower();
  if (domain.isEmpty()) return h == cookieDomain.toLower();
  if (h == domain) return true;
  return h.endsWith(QLatin1Char('.') + domain);
}

bool pathMatches(const QString& cookiePath, const QString& requestPath) {
  const QString path = cookiePath.isEmpty() ? QStringLiteral("/") : cookiePath;
  if (path == QLatin1String("/")) return true;
  if (requestPath == path) return true;
  if (requestPath.startsWith(path)) {
    if (path.endsWith(QLatin1Char('/'))) return true;
    return path.size() < requestPath.size() && requestPath.at(path.size()) == QLatin1Char('/');
  }
  return false;
}

}  // namespace

LeetCodeCookie LeetCodeCookie::fromNetworkCookie(const QNetworkCookie& cookie) {
  LeetCodeCookie out;
  out.name = QString::fromUtf8(cookie.name());
  out.value = QString::fromUtf8(cookie.value());
  out.domain = cookie.domain();
  out.path = cookie.path();
  if (out.path.isEmpty()) out.path = QStringLiteral("/");
  out.secure = cookie.isSecure();
  out.httpOnly = cookie.isHttpOnly();
  out.hostOnly = cookie.domain().isEmpty();
  out.expires = cookie.expirationDate();
  return out;
}

QNetworkCookie LeetCodeCookie::toNetworkCookie() const {
  QNetworkCookie cookie(name.toUtf8(), value.toUtf8());
  if (!domain.isEmpty() && !hostOnly) cookie.setDomain(domain);
  cookie.setPath(path.isEmpty() ? QStringLiteral("/") : path);
  cookie.setSecure(secure);
  cookie.setHttpOnly(httpOnly);
  if (expires.isValid()) cookie.setExpirationDate(expires);
  return cookie;
}

bool LeetCodeCookie::appliesTo(const QUrl& url) const {
  if (!url.isValid() || name.isEmpty()) return false;
  if (secure && url.scheme() != QLatin1String("https")) return false;
  if (expires.isValid() && expires.toUTC() <= QDateTime::currentDateTimeUtc()) return false;
  if (hostOnly) {
    if (url.host().compare(domain, Qt::CaseInsensitive) != 0) return false;
  } else if (!domainMatches(domain, url.host())) {
    return false;
  }
  return pathMatches(path, url.path());
}

QString LeetCodeCookie::redactedDescription() const {
  return QStringLiteral(
             "Cookie(name=%1, domain=%2, path=%3, secure=%4, httpOnly=%5, "
             "expires=%6, value=<REDACTED>)")
      .arg(name, domain, path)
      .arg(secure)
      .arg(httpOnly)
      .arg(expires.isValid() ? expires.toString(Qt::ISODate) : QStringLiteral("session"));
}

bool LeetCodeCookie::operator==(const LeetCodeCookie& other) const {
  return name == other.name && value == other.value && domain == other.domain &&
         path == other.path && secure == other.secure && httpOnly == other.httpOnly &&
         hostOnly == other.hostOnly && expires == other.expires;
}

QString cookieKey(const LeetCodeCookie& cookie) {
  return cookie.name + QLatin1Char('|') + cookie.domain + QLatin1Char('|') + cookie.path;
}

QList<LeetCodeCookie> cookiesForUrl(const QList<LeetCodeCookie>& cookies, const QUrl& url) {
  QList<LeetCodeCookie> result;
  for (const LeetCodeCookie& cookie : cookies) {
    if (cookie.appliesTo(url)) result.append(cookie);
  }
  return result;
}

}  // namespace alg::lc
