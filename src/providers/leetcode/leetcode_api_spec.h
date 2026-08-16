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

// 全量题目状态 REST 端点（V1.9 快路径）：单请求返回 stat_status_pairs
// （frontend_question_id / question__title_slug / question__title / status /
// difficulty.level / paid_only），用于刷 ✅ 与 slug 差分检测新题。
// 匿名可访问（status 为空），登录后 status 为 ac / notac / null。
inline QString allProblemsEndpoint(Site s) {
  return siteBaseUrl(s) + QStringLiteral("/api/problems/all/");
}

// GraphQL operation 名（TDD 6.2.1）
inline constexpr const char* kOpUserStatus = "userStatus";
inline constexpr const char* kOpProblemList = "problemsetQuestionList";
inline constexpr const char* kOpQuestionData = "questionData";
inline constexpr const char* kOpQuestionTitle = "questionTitle";

// userStatus：登录 ID 在 username/userSlug；cn 网页昵称常在资料接口 realName。
inline constexpr const char* kUserStatusQuery =
    "query userStatus { userStatus { isSignedIn username realName userSlug avatar } }";

inline constexpr const char* kOpUserPublicProfile = "userPublicProfile";
inline constexpr const char* kUserPublicProfileQueryCn =
    "query userPublicProfile($userSlug: String!) { userProfilePublicProfile(userSlug: $userSlug) { "
    "profile { realName userAvatar userSlug } } }";
inline constexpr const char* kUserPublicProfileQueryCom =
    "query userPublicProfile($username: String!) { matchedUser(username: $username) { "
    "username profile { realName userAvatar userSlug } } }";

}  // namespace alg::lc
