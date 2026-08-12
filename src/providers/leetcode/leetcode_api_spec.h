#pragma once

#include <QString>

// LeetCode 端点与 GraphQL operation 常量（TDD 6.2.1 契约 / 6.2.2 分层）。
// 注意：cn / com 站点历史上存在 Cookie 名称与个别端点差异，联调回填见 6.2.2。

namespace alg::lc {

enum class Site { Cn, Com };

inline QString siteBaseUrl(Site s) {
  return s == Site::Com ? QStringLiteral("https://leetcode.com")
                        : QStringLiteral("https://leetcode.cn");
}

inline QString graphqlEndpoint(Site s) {
  return siteBaseUrl(s) + QStringLiteral("/graphql/");
}

inline QString submitEndpoint(Site s, const QString& titleSlug) {
  return siteBaseUrl(s) + QStringLiteral("/problems/") + titleSlug + QStringLiteral("/submit/");
}

inline QString checkEndpoint(Site s, const QString& submissionId) {
  return siteBaseUrl(s) + QStringLiteral("/submissions/detail/") + submissionId +
         QStringLiteral("/check/");
}

// GraphQL operation 名（TDD 6.2.1）
inline constexpr const char* kOpUserStatus = "userStatus";
inline constexpr const char* kOpProblemList = "problemsetQuestionList";
inline constexpr const char* kOpQuestionData = "questionData";

}  // namespace alg::lc
