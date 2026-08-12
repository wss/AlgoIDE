#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QUrl>

class QNetworkCookie;

// 结构化 LeetCode Cookie（WebEngine 登录 PoC，TDD 6.1.2）。
// 业务代码不直接依赖 QWebEngineCookieStore / QNetworkCookie：
// 一律经本结构体转换与筛选，禁止以硬编码 Cookie 名称判定登录态。

namespace alg::lc {

struct LeetCodeCookie {
  QString name;
  QString value;
  QString domain;
  QString path;
  bool secure = false;
  bool httpOnly = false;
  bool hostOnly = false;  // 无 Domain 属性的 host-only Cookie
  QDateTime expires;      // 无效/空 = 会话 Cookie

  static LeetCodeCookie fromNetworkCookie(const QNetworkCookie& cookie);
  QNetworkCookie toNetworkCookie() const;

  // 按 domain/path/secure/expires 判定是否适用于目标 URL（RFC 6265 语义简化版）
  bool appliesTo(const QUrl& url) const;

  // 日志脱敏：只含 name/domain/path/属性，value 恒为 <REDACTED>
  QString redactedDescription() const;

  bool operator==(const LeetCodeCookie& other) const;
};

// 唯一键：name + domain + path（同键 Cookie 覆盖）
QString cookieKey(const LeetCodeCookie& cookie);

// 筛选适用于目标 URL 的 Cookie 列表
QList<LeetCodeCookie> cookiesForUrl(const QList<LeetCodeCookie>& cookies, const QUrl& url);

// 序列化 Cookie 列表为 JSON（供 DPAPI 加密落库；明文只允许存在于内存）。
// 解析失败（含旧格式明文 Cookie 串）返回空列表，由上层决定清除旧会话。
QByteArray serializeCookies(const QList<LeetCodeCookie>& cookies);
QList<LeetCodeCookie> deserializeCookies(const QByteArray& data);

// 拼接 "k=v; k2=v2" Cookie 请求头（仅含适用于 url 的 Cookie），供 NetworkClient 注入。
// 日志红线：value 不落日志，调用方使用 redactedDescription()。
QByteArray cookieHeader(const QList<LeetCodeCookie>& cookies, const QUrl& url);

}  // namespace alg::lc
