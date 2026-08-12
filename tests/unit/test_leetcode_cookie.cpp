#include <gtest/gtest.h>

#include <QNetworkCookie>
#include <QUrl>

#include "providers/leetcode/leetcode_cookie.h"

using namespace alg::lc;

namespace {

LeetCodeCookie makeCookie(const QString& name, const QString& domain,
                          const QString& path = QStringLiteral("/"), bool secure = true) {
  LeetCodeCookie c;
  c.name = name;
  c.value = QStringLiteral("secret-value");
  c.domain = domain;
  c.path = path;
  c.secure = secure;
  return c;
}

}  // namespace

TEST(LeetCodeCookie, AppliesToMatchingDomainAndSubdomains) {
  const LeetCodeCookie c =
      makeCookie(QStringLiteral("LEETCODE_SESSION"), QStringLiteral("leetcode.cn"));
  EXPECT_TRUE(c.appliesTo(QUrl(QStringLiteral("https://leetcode.cn/graphql/"))));
  EXPECT_TRUE(c.appliesTo(QUrl(QStringLiteral("https://sub.leetcode.cn/problems/"))));
  EXPECT_FALSE(c.appliesTo(QUrl(QStringLiteral("https://leetcode.com/graphql/"))));
}

TEST(LeetCodeCookie, HostOnlyCookieAppliesOnlyToExactHost) {
  LeetCodeCookie c = makeCookie(QStringLiteral("hostonly"), QStringLiteral("leetcode.cn"));
  c.hostOnly = true;
  EXPECT_TRUE(c.appliesTo(QUrl(QStringLiteral("https://leetcode.cn/"))));
  EXPECT_FALSE(c.appliesTo(QUrl(QStringLiteral("https://api.leetcode.cn/"))));
}

TEST(LeetCodeCookie, PathBoundaryMustMatch) {
  const LeetCodeCookie c = makeCookie(QStringLiteral("path-cookie"), QStringLiteral("leetcode.cn"),
                                      QStringLiteral("/problems"));
  EXPECT_TRUE(c.appliesTo(QUrl(QStringLiteral("https://leetcode.cn/problems/two-sum/"))));
  EXPECT_TRUE(c.appliesTo(QUrl(QStringLiteral("https://leetcode.cn/problems"))));
  EXPECT_FALSE(c.appliesTo(QUrl(QStringLiteral("https://leetcode.cn/problemset/"))));
}

TEST(LeetCodeCookie, SecureCookieIsNotSentOverPlainHttp) {
  const LeetCodeCookie c =
      makeCookie(QStringLiteral("secure-cookie"), QStringLiteral("leetcode.cn"));
  EXPECT_FALSE(c.appliesTo(QUrl(QStringLiteral("http://leetcode.cn/"))));
  EXPECT_TRUE(c.appliesTo(QUrl(QStringLiteral("https://leetcode.cn/"))));
}

TEST(LeetCodeCookie, ExpiredCookieIsFilteredOut) {
  LeetCodeCookie c = makeCookie(QStringLiteral("expired"), QStringLiteral("leetcode.cn"));
  c.expires = QDateTime::currentDateTimeUtc().addSecs(-60);
  EXPECT_FALSE(c.appliesTo(QUrl(QStringLiteral("https://leetcode.cn/"))));
  c.expires = QDateTime::currentDateTimeUtc().addSecs(3600);
  EXPECT_TRUE(c.appliesTo(QUrl(QStringLiteral("https://leetcode.cn/"))));
}

TEST(LeetCodeCookie, RedactedDescriptionNeverContainsValue) {
  LeetCodeCookie c = makeCookie(QStringLiteral("LEETCODE_SESSION"), QStringLiteral("leetcode.cn"));
  c.value = QStringLiteral("super-secret-token");
  const QString desc = c.redactedDescription();
  EXPECT_TRUE(desc.contains(QStringLiteral("LEETCODE_SESSION")));
  EXPECT_TRUE(desc.contains(QStringLiteral("leetcode.cn")));
  EXPECT_TRUE(desc.contains(QStringLiteral("<REDACTED>")));
  EXPECT_FALSE(desc.contains(QStringLiteral("super-secret-token")));
}

TEST(LeetCodeCookie, NetworkCookieRoundTripPreservesFields) {
  LeetCodeCookie c = makeCookie(QStringLiteral("csrftoken"), QStringLiteral(".leetcode.cn"));
  c.httpOnly = true;
  c.value = QStringLiteral("abc123");

  const QNetworkCookie net = c.toNetworkCookie();
  const LeetCodeCookie back = LeetCodeCookie::fromNetworkCookie(net);
  EXPECT_EQ(back, c);
}

TEST(LeetCodeCookie, CookiesForUrlFiltersByAttributes) {
  const QList<LeetCodeCookie> cookies = {
      makeCookie(QStringLiteral("session"), QStringLiteral("leetcode.cn")),
      makeCookie(QStringLiteral("other"), QStringLiteral("leetcode.com")),
      makeCookie(QStringLiteral("http-only"), QStringLiteral("leetcode.cn"), QStringLiteral("/"),
                 /*secure=*/false),
  };
  const QList<LeetCodeCookie> matched =
      cookiesForUrl(cookies, QUrl(QStringLiteral("http://leetcode.cn/")));
  ASSERT_EQ(matched.size(), 1);
  EXPECT_EQ(matched[0].name, QStringLiteral("http-only"));
}

TEST(LeetCodeCookie, CookieKeyIsUniqueByNameDomainPath) {
  LeetCodeCookie a =
      makeCookie(QStringLiteral("k"), QStringLiteral("leetcode.cn"), QStringLiteral("/"));
  LeetCodeCookie b =
      makeCookie(QStringLiteral("k"), QStringLiteral("leetcode.cn"), QStringLiteral("/api"));
  EXPECT_NE(cookieKey(a), cookieKey(b));
  b.path = QStringLiteral("/");
  EXPECT_EQ(cookieKey(a), cookieKey(b));
}

TEST(LeetCodeCookie, SerializeDeserializeRoundTripPreservesAllFields) {
  LeetCodeCookie session = makeCookie(QStringLiteral("LEETCODE_SESSION"), QStringLiteral("leetcode.cn"));
  session.value = QStringLiteral("s3cr3t");
  session.httpOnly = true;
  session.hostOnly = true;

  LeetCodeCookie csrf = makeCookie(QStringLiteral("csrftoken"), QStringLiteral(".leetcode.cn"));
  csrf.value = QStringLiteral("token-123");
  csrf.path = QStringLiteral("/api");
  csrf.expires = QDateTime::currentDateTimeUtc().addSecs(3600);

  const QByteArray blob = serializeCookies({session, csrf});
  const QList<LeetCodeCookie> back = deserializeCookies(blob);

  ASSERT_EQ(back.size(), 2);
  EXPECT_EQ(back[0], session);
  EXPECT_EQ(back[1], csrf);
}

TEST(LeetCodeCookie, DeserializeSessionCookieWithoutExpiryStaysSessionCookie) {
  const LeetCodeCookie session =
      makeCookie(QStringLiteral("LEETCODE_SESSION"), QStringLiteral("leetcode.cn"));
  const QList<LeetCodeCookie> back = deserializeCookies(serializeCookies({session}));
  ASSERT_EQ(back.size(), 1);
  EXPECT_FALSE(back[0].expires.isValid());
}

TEST(LeetCodeCookie, DeserializeRejectsLegacyPlainCookieFormat) {
  // 旧版（桥页面 + 粘贴）落库的是明文 "k=v; k2=v2"，非本格式 → 空列表（上层清除旧会话）
  EXPECT_TRUE(deserializeCookies("LEETCODE_SESSION=abc; csrftoken=xyz").isEmpty());
}

TEST(LeetCodeCookie, DeserializeRejectsGarbage) {
  EXPECT_TRUE(deserializeCookies("not json at all").isEmpty());
  EXPECT_TRUE(deserializeCookies("{}").isEmpty());  // 非数组
  EXPECT_TRUE(deserializeCookies("[]").isEmpty());   // 空数组合法但为空
}

TEST(LeetCodeCookie, CookieHeaderJoinsApplicableCookies) {
  const QList<LeetCodeCookie> cookies = {
      makeCookie(QStringLiteral("LEETCODE_SESSION"), QStringLiteral("leetcode.cn")),
      makeCookie(QStringLiteral("csrftoken"), QStringLiteral("leetcode.cn")),
      makeCookie(QStringLiteral("foreign"), QStringLiteral("leetcode.com")),
      makeCookie(QStringLiteral("insecure"), QStringLiteral("leetcode.cn"), QStringLiteral("/"),
                 /*secure=*/false),
  };
  // https：secure / 非 secure 均适用；跨域 Cookie 不注入
  const QByteArray httpsHeader =
      cookieHeader(cookies, QUrl(QStringLiteral("https://leetcode.cn/graphql/")));
  EXPECT_TRUE(httpsHeader.contains("LEETCODE_SESSION=secret-value"));
  EXPECT_TRUE(httpsHeader.contains("csrftoken=secret-value"));
  EXPECT_TRUE(httpsHeader.contains("insecure=secret-value"));
  EXPECT_FALSE(httpsHeader.contains("foreign="));
  EXPECT_TRUE(httpsHeader.contains("; "));

  // http：secure Cookie 一律排除，仅剩非 secure
  const QByteArray httpHeader =
      cookieHeader(cookies, QUrl(QStringLiteral("http://leetcode.cn/")));
  EXPECT_FALSE(httpHeader.contains("LEETCODE_SESSION="));
  EXPECT_FALSE(httpHeader.contains("csrftoken="));
  EXPECT_TRUE(httpHeader.contains("insecure=secret-value"));
}

TEST(LeetCodeCookie, CookieHeaderEmptyWhenNothingApplies) {
  const QList<LeetCodeCookie> cookies = {
      makeCookie(QStringLiteral("foreign"), QStringLiteral("leetcode.com"))};
  EXPECT_TRUE(
      cookieHeader(cookies, QUrl(QStringLiteral("https://leetcode.cn/"))).isEmpty());
}
