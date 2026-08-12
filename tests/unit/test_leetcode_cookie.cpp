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
