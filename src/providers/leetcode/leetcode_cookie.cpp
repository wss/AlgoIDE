#include "providers/leetcode/leetcode_cookie.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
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

QByteArray serializeCookies(const QList<LeetCodeCookie>& cookies) {
  QJsonArray array;
  for (const LeetCodeCookie& cookie : cookies) {
    QJsonObject obj;
    obj.insert(QStringLiteral("name"), cookie.name);
    obj.insert(QStringLiteral("value"), cookie.value);
    obj.insert(QStringLiteral("domain"), cookie.domain);
    obj.insert(QStringLiteral("path"), cookie.path);
    obj.insert(QStringLiteral("secure"), cookie.secure);
    obj.insert(QStringLiteral("httpOnly"), cookie.httpOnly);
    obj.insert(QStringLiteral("hostOnly"), cookie.hostOnly);
    if (cookie.expires.isValid())
      obj.insert(QStringLiteral("expires"),
                 cookie.expires.toString(Qt::ISODateWithMs));
    array.append(obj);
  }
  return QJsonDocument(array).toJson(QJsonDocument::Compact);
}

QList<LeetCodeCookie> deserializeCookies(const QByteArray& data) {
  QList<LeetCodeCookie> result;
  QJsonParseError parseError;
  const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
  if (parseError.error != QJsonParseError::NoError || !doc.isArray()) return result;

  const QJsonArray array = doc.array();
  result.reserve(array.size());
  for (const QJsonValue& value : array) {
    const QJsonObject obj = value.toObject();
    const QString name = obj.value(QStringLiteral("name")).toString();
    if (name.isEmpty()) continue;
    LeetCodeCookie cookie;
    cookie.name = name;
    cookie.value = obj.value(QStringLiteral("value")).toString();
    cookie.domain = obj.value(QStringLiteral("domain")).toString();
    cookie.path = obj.value(QStringLiteral("path")).toString();
    if (cookie.path.isEmpty()) cookie.path = QStringLiteral("/");
    cookie.secure = obj.value(QStringLiteral("secure")).toBool(false);
    cookie.httpOnly = obj.value(QStringLiteral("httpOnly")).toBool(false);
    cookie.hostOnly = obj.value(QStringLiteral("hostOnly")).toBool(false);
    const QString expires = obj.value(QStringLiteral("expires")).toString();
    if (!expires.isEmpty())
      cookie.expires = QDateTime::fromString(expires, Qt::ISODateWithMs);
    result.append(cookie);
  }
  return result;
}

QByteArray cookieHeader(const QList<LeetCodeCookie>& cookies, const QUrl& url) {
  QStringList pairs;
  const QList<LeetCodeCookie> applicable = cookiesForUrl(cookies, url);
  pairs.reserve(applicable.size());
  for (const LeetCodeCookie& cookie : applicable) {
    pairs << cookie.name + QLatin1Char('=') + cookie.value;
  }
  return pairs.join(QStringLiteral("; ")).toUtf8();
}

}  // namespace alg::lc
