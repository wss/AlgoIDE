// leetcode_probe：LeetCode 接口联调探测工具（TDD 6.2.2 工作包）。
// 用于验证 TDD 6.2.1 基线契约，输出 JSON 供回填契约表与生成测试 fixture。
//
// 用法：
//   algoide-probe --cookie-file cookies.txt --site cn [--list 10] [--detail two-sum] [--submit
//   two-sum]
//   algoide-probe --use-app-session --site cn [--list 10] [--detail two-sum]
//                 [--submit two-sum --code-file workspace/solution.cpp]
//   algoide-probe --use-app-session --site cn --check <submission_id>
//                 （仅轮询已有提交的判题结果，不重新提交）
// 说明：
//   --cookie-file   浏览器 DevTools → Application → Cookies 里任意域名的 Cookie 原始字符串。
//   --use-app-session 读取 AlgoIDE 应用会话（%APPDATA%/AlgoIDE/algoide.db → DPAPI 解密），
//                     无需手动复制 Cookie；与 --cookie-file 互斥。
//   --site cn|com    默认 cn。
//   --list N         拉取题目列表前 N 条，输出 problemset_list.json。
//   --detail slug    拉取题目详情，输出 question_detail.json（默认 two-sum）。
//   --submit slug    真实提交一次（会真实判题！慎用，默认不提交），输出 submit_result.json
//                    与 check_result.json；--code-file 指定提交代码（默认内置 Two Sum AC 解）。
//   --out-dir dir    JSON 输出目录（默认 probe-out）。
//   所有 JSON 输出到 --out-dir 目录，文件名与 TDD 6.2.1 契约条目对应。

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QTextStream>
#include <QThread>
#include <QTimer>
#include <QUrl>

#include "infra/secure_storage.h"
#include "infra/sqlite_store.h"
#include "providers/leetcode/leetcode_cookie.h"
#include "providers/leetcode/leetcode_session_store.h"

namespace {

const char* kUserAgent =
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/124.0.0.0 Safari/537.36";

const char* kBuiltinTwoSum =
    "#include <unordered_map>\n"
    "#include <vector>\n"
    "using namespace std;\n"
    "class Solution {\n"
    "public:\n"
    "    vector<int> twoSum(vector<int>& nums, int target) {\n"
    "        unordered_map<int, int> idx;\n"
    "        for (int i = 0; i < (int)nums.size(); ++i) {\n"
    "            if (idx.count(target - nums[i])) return {idx[target - nums[i]], i};\n"
    "            idx[nums[i]] = i;\n"
    "        }\n"
    "        return {};\n"
    "    }\n"
    "};\n";

struct HttpResult {
  int httpStatus = 0;
  QByteArray body;
  QString error;
};

QString baseUrl(const QString& site) {
  return site == "com" ? "https://leetcode.com" : "https://leetcode.cn";
}

// 同步 POST JSON（内部跑事件循环，最多等 timeoutMs）。
HttpResult postJson(QNetworkAccessManager* nam, const QString& url, const QJsonDocument& doc,
                    const QByteArray& cookie, const QByteArray& csrfToken, int timeoutMs = 20000) {
  QNetworkRequest req{QUrl(url)};
  req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
  req.setRawHeader("User-Agent", kUserAgent);
  if (!cookie.isEmpty()) req.setRawHeader("Cookie", cookie);
  if (!csrfToken.isEmpty()) req.setRawHeader("x-csrftoken", csrfToken);
  const QUrl originUrl{url};
  req.setRawHeader("Origin", originUrl.scheme().toUtf8() + "://" + originUrl.host().toUtf8());
  req.setRawHeader("Referer", url.toUtf8());

  QNetworkReply* reply = nam->post(req, doc.toJson(QJsonDocument::Compact));
  QEventLoop loop;
  QTimer timer;
  timer.setSingleShot(true);
  QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
  QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
  timer.start(timeoutMs);
  loop.exec();

  HttpResult r;
  if (!reply->isFinished()) {
    r.error = "timeout";
  } else {
    r.httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    r.body = reply->readAll();
    if (reply->error() != QNetworkReply::NoError) r.error = reply->errorString();
  }
  reply->deleteLater();
  return r;
}

HttpResult getJson(QNetworkAccessManager* nam, const QString& url, const QByteArray& cookie,
                   int timeoutMs = 20000) {
  QNetworkRequest req{QUrl(url)};
  req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
  req.setRawHeader("User-Agent", kUserAgent);
  if (!cookie.isEmpty()) req.setRawHeader("Cookie", cookie);

  QNetworkReply* reply = nam->get(req);
  QEventLoop loop;
  QTimer timer;
  timer.setSingleShot(true);
  QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
  QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
  timer.start(timeoutMs);
  loop.exec();

  HttpResult r;
  if (!reply->isFinished()) {
    r.error = "timeout";
  } else {
    r.httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    r.body = reply->readAll();
    if (reply->error() != QNetworkReply::NoError) r.error = reply->errorString();
  }
  reply->deleteLater();
  return r;
}

bool saveJson(const QString& outDir, const QString& name, const QJsonDocument& doc) {
  QDir dir(outDir);
  if (!dir.exists() && !dir.mkpath(".")) return false;
  QFile f(dir.filePath(name));
  if (!f.open(QIODevice::WriteOnly)) return false;
  f.write(doc.toJson(QJsonDocument::Indented));
  qInfo().noquote() << "  -> 已保存" << dir.filePath(name);
  return true;
}

// 保存原始响应体（失败诊断用，联调回填依据）。
bool saveRaw(const QString& outDir, const QString& name, const QByteArray& data) {
  QDir dir(outDir);
  if (!dir.exists() && !dir.mkpath(".")) return false;
  QFile f(dir.filePath(name));
  if (!f.open(QIODevice::WriteOnly)) return false;
  f.write(data);
  return true;
}

// 解析 QJsonValue 为 QJsonDocument（含查错信息）
QJsonDocument parseBody(const QByteArray& body, QString* error) {
  QJsonParseError pe;
  QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
  if (pe.error != QJsonParseError::NoError) {
    *error = "JSON 解析失败: " + pe.errorString();
    return {};
  }
  return doc;
}

// 从 Cookie 列表取适用于 url 的 csrftoken 值（提交头 x-csrftoken 用）。
QByteArray csrfFromCookies(const QList<alg::lc::LeetCodeCookie>& cookies, const QUrl& url) {
  for (const auto& c : alg::lc::cookiesForUrl(cookies, url)) {
    if (c.name == QLatin1String("csrftoken")) return c.value.toUtf8();
  }
  return {};
}

// --- 示例输出解析诊断 ----------------------------------------------------

QString stripHtmlTags(QString text) {
  static const QRegularExpression tagRe(QStringLiteral("<[^>]*>"));
  text.replace(QRegularExpression(QStringLiteral("<br\\s*/?>")), QStringLiteral("\n"));
  text.replace(tagRe, QString());
  text.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
  text.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
  text.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
  text.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
  text.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
  return text.trimmed();
}

// 提取题面 HTML 中所有 <pre> 块的纯文本（示例输入/输出所在容器，联调诊断用）。
QStringList extractPreBlocks(const QString& html) {
  QStringList blocks;
  const QRegularExpression preRe(
      QStringLiteral("<pre[^>]*>(.*?)</pre>"),
      QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
  QRegularExpressionMatchIterator it = preRe.globalMatch(html);
  while (it.hasNext()) {
    const QRegularExpressionMatch m = it.next();
    blocks << stripHtmlTags(m.captured(1));
  }
  return blocks;
}

// --- 各探测操作 ----------------------------------------------------------

// userStatus：登录态校验（TDD 6.2.1.1）
int probeUserStatus(QNetworkAccessManager* nam, const QString& site, const QByteArray& cookie,
                    const QString& outDir) {
  QJsonObject query{{"operationName", "userStatus"},
                    {"variables", QJsonObject()},
                    {"query", "query userStatus { userStatus { isSignedIn username } }"}};
  auto res = postJson(nam, baseUrl(site) + "/graphql/", QJsonDocument(query), cookie, {});
  if (!res.error.isEmpty() || res.httpStatus != 200) {
    qWarning().noquote() << "[userStatus] 失败" << res.httpStatus << res.error;
    saveRaw(outDir, "user_status_raw.json", res.body);
    return 1;
  }
  QString err;
  auto doc = parseBody(res.body, &err);
  if (doc.isNull()) {
    qWarning().noquote() << "[userStatus]" << err;
    saveRaw(outDir, "user_status_raw.json", res.body);
    return 1;
  }
  auto status = doc.object().value("data").toObject().value("userStatus").toObject();
  const bool signedIn = status.value("isSignedIn").toBool(false);
  const QString username = status.value("username").toString();
  qInfo().noquote() << "[userStatus] isSignedIn =" << signedIn
                    << ", username =" << (signedIn ? username : "(未登录)");
  saveJson(outDir, "user_status.json", doc);
  return signedIn ? 0 : 2;  // 2 = 未登录，不再继续
}

// problemsetQuestionList：题目列表（TDD 6.2.1.2）
int probeList(QNetworkAccessManager* nam, const QString& site, const QByteArray& cookie,
              const QString& outDir, int limit) {
  QJsonObject query{
      {"operationName", "problemsetQuestionList"},
      {"variables",
       QJsonObject{
           {"categorySlug", ""}, {"skip", 0}, {"limit", limit}, {"filters", QJsonObject()}}},
      {"query",
       "query problemsetQuestionList($categorySlug: String, $limit: Int, "
       "$skip: Int, $filters: QuestionListFilterInput) { "
       "problemsetQuestionList(categorySlug: $categorySlug, limit: $limit, "
       "skip: $skip, filters: $filters) { total questions { "
       "frontendQuestionId title titleSlug difficulty topicTags { slug name } "
       "} } }"}};
  auto res = postJson(nam, baseUrl(site) + "/graphql/", QJsonDocument(query), cookie, {});
  if (!res.error.isEmpty() || res.httpStatus != 200) {
    qWarning().noquote() << "[list] 失败" << res.httpStatus << res.error;
    saveRaw(outDir, "list_raw.json", res.body);
    return 1;
  }
  QString err;
  auto doc = parseBody(res.body, &err);
  if (doc.isNull()) {
    qWarning().noquote() << "[list]" << err;
    saveRaw(outDir, "list_raw.json", res.body);
    return 1;
  }
  auto list = doc.object().value("data").toObject().value("problemsetQuestionList").toObject();
  const int total = list.value("total").toInt();
  const auto questions = list.value("questions").toArray();
  qInfo().noquote() << "[list] total =" << total << ", 返回" << questions.size() << "条";
  for (int i = 0; i < questions.size(); ++i) {
    auto q = questions.at(i).toObject();
    qInfo().noquote() << "  #" << q.value("frontendQuestionId").toString()
                      << q.value("titleSlug").toString() << "[" << q.value("difficulty").toString()
                      << "]";
  }
  saveJson(outDir, "problemset_list.json", doc);
  return 0;
}

// questionData：题目详情（TDD 6.2.1.3），返回 questionId（供提交用）。
// M3：增拉 exampleTestcaseList（示例输入数组），并诊断 content HTML 的 <pre> 块
// 以确定示例输出解析规则。
QString probeDetail(QNetworkAccessManager* nam, const QString& site, const QByteArray& cookie,
                    const QString& outDir, const QString& slug) {
  QJsonObject query{
      {"operationName", "questionData"},
      {"variables", QJsonObject{{"titleSlug", slug}}},
      {"query",
       "query questionData($titleSlug: String!) { question(titleSlug: $titleSlug) { "
       "questionId questionFrontendId title titleSlug translatedTitle difficulty "
       "content translatedContent sampleTestCase exampleTestcaseList metaData "
       "codeSnippets { lang langSlug code } "
       "topicTags { slug name translatedName } } }"}};
  auto res = postJson(nam, baseUrl(site) + "/graphql/", QJsonDocument(query), cookie, {});
  if (!res.error.isEmpty() || res.httpStatus != 200) {
    qWarning().noquote() << "[detail] 失败" << res.httpStatus << res.error;
    saveRaw(outDir, "detail_raw.json", res.body);
    return {};
  }
  QString err;
  auto doc = parseBody(res.body, &err);
  if (doc.isNull()) {
    qWarning().noquote() << "[detail]" << err;
    saveRaw(outDir, "detail_raw.json", res.body);
    return {};
  }
  auto q = doc.object().value("data").toObject().value("question").toObject();
  const QString questionId = q.value("questionId").toString();
  const QString frontendId = q.value("questionFrontendId").toString();
  const QString title = q.value("title").toString();
  qInfo().noquote() << "[detail] questionId =" << questionId << ", 题号" << frontendId
                    << ", title =" << title << ", slug =" << slug;
  // 打印 C++ 代码片段（验证 codeSnippets 结构）
  const auto snippets = q.value("codeSnippets").toArray();
  for (const auto& s : snippets) {
    auto so = s.toObject();
    if (so.value("langSlug").toString() == "cpp") {
      qInfo().noquote() << "  [cpp 模板]" << so.value("code").toString().left(120) << "...";
    }
  }
  // M3 联调：示例输入数组与输出解析诊断
  const QString sample = q.value("sampleTestCase").toString();
  qInfo().noquote() << "  [sampleTestCase]" << sample.left(120);
  const QJsonArray exampleList = q.value("exampleTestcaseList").toArray();
  qInfo().noquote() << "  [exampleTestcaseList] 共" << exampleList.size() << "组";
  for (int i = 0; i < exampleList.size(); ++i) {
    qInfo().noquote() << QStringLiteral("    [%1]").arg(i + 1) << exampleList.at(i).toString().left(100);
  }
  const QString content = q.value("content").toString();
  const QStringList preBlocks = extractPreBlocks(content);
  qInfo().noquote() << "  [content <pre>] 共" << preBlocks.size() << "块";
  for (int i = 0; i < preBlocks.size(); ++i) {
    qInfo().noquote() << QStringLiteral("    <pre>[%1]").arg(i + 1)
                      << preBlocks.at(i).left(200).replace('\n', ' ');
  }
  saveJson(outDir, "question_detail.json", doc);
  return questionId;
}

// 轮询判题结果（submission check，TDD 6.2.1.5）
// 首轮 2s，之后每 2s 一轮，最多 30 轮（联调探测；产品内为 2s 快轮询 + 60s×5 兜底，见 TDD 6.9）。
int pollCheck(QNetworkAccessManager* nam, const QString& site, const QByteArray& cookie,
              const QString& outDir, const QString& submissionId) {
  for (int i = 0; i < 30; ++i) {
    QThread::msleep(2000);
    auto cr =
        getJson(nam, baseUrl(site) + "/submissions/detail/" + submissionId + "/check/", cookie);
    if (!cr.error.isEmpty() || cr.httpStatus != 200) {
      qWarning().noquote() << "[check] 失败" << cr.httpStatus << cr.error;
      return 1;
    }
    QString err;
    auto cdoc = parseBody(cr.body, &err);
    if (cdoc.isNull()) {
      qWarning().noquote() << "[check]" << err;
      saveRaw(outDir, "check_raw.json", cr.body);
      return 1;
    }
    const auto obj = cdoc.object();
    const QString state = obj.value("state").toString();
    const QString statusMsg = obj.value("status_msg").toString();
    const int statusCode = obj.value("status_code").toInt();
    qInfo().noquote() << "[check] 第" << i + 1 << "次轮询 state =" << state
                      << " status_msg =" << statusMsg << " status_code =" << statusCode;
    if (state == "SUCCESS") {
      // 契约回填：完整打印判题字段。
      // memory 实测为字节数字，人类可读文案在 status_memory（2026-08-13 回填）。
      QString memText = obj.value("status_memory").toString();
      if (memText.isEmpty()) {
        const QJsonValue mem = obj.value("memory");
        memText = mem.isDouble()
                      ? QStringLiteral("%1 MB").arg(mem.toVariant().toLongLong() / 1048576.0, 0,
                                                    'f', 1)
                      : mem.toString();
      }
      qInfo().noquote()
          << "[check] total_correct =" << obj.value("total_correct").toInt()
          << " total_testcases =" << obj.value("total_testcases").toInt()
          << " runtime =" << obj.value("status_runtime").toString() << " memory =" << memText;
      if (!obj.value("code_output").toString().isEmpty())
        qInfo().noquote() << "[check] code_output(期望) =" << obj.value("code_output").toString().left(200);
      if (!obj.value("code_answer").toString().isEmpty())
        qInfo().noquote() << "[check] code_answer(实际) =" << obj.value("code_answer").toString().left(200);
      if (!obj.value("compile_error").toString().isEmpty())
        qInfo().noquote() << "[check] compile_error =" << obj.value("compile_error").toString().left(200);
      if (!obj.value("runtime_error").toString().isEmpty())
        qInfo().noquote() << "[check] runtime_error =" << obj.value("runtime_error").toString().left(200);
      saveJson(outDir, "check_result.json", cdoc);
      return 0;
    }
  }
  qWarning().noquote() << "[check] 30 次轮询仍未出结果";
  return 1;
}

// submit：真实提交 + 轮询判题（TDD 6.2.1.4 / 6.2.1.5，仅 --submit 时执行）
int probeSubmit(QNetworkAccessManager* nam, const QString& site, const QByteArray& cookie,
                const QByteArray& csrf, const QString& outDir, const QString& slug,
                const QString& questionId, const QString& code) {
  if (questionId.isEmpty()) {
    qWarning().noquote() << "[submit] 缺 questionId，跳过";
    return 1;
  }
  QJsonObject submitBody{
      {"lang", "cpp"},
      {"question_id", questionId},
      {"typed_code", code},
  };
  qInfo().noquote() << "[submit] 提交" << slug << "(questionId=" << questionId
                    << ", code=" << code.size() << "字节)...";
  auto res = postJson(nam, baseUrl(site) + "/problems/" + slug + "/submit/",
                      QJsonDocument(submitBody), cookie, csrf);
  if (!res.error.isEmpty() || res.httpStatus != 200) {
    qWarning().noquote() << "[submit] 失败" << res.httpStatus << res.error
                         << QString::fromUtf8(res.body).left(300);
    return 1;
  }
  QString err;
  auto doc = parseBody(res.body, &err);
  if (doc.isNull()) {
    qWarning().noquote() << "[submit]" << err;
    return 1;
  }
  // 联调回填（2026-08-13）：leetcode.cn 返回数字 submission_id（非字符串），两种形态兼容。
  const QJsonValue sid = doc.object().value("submission_id");
  const QString submissionId =
      sid.isDouble() ? QString::number(sid.toVariant().toLongLong()) : sid.toString();
  qInfo().noquote() << "[submit] submission_id =" << submissionId;
  if (submissionId.isEmpty()) {
    qWarning().noquote() << "[submit] 响应缺少 submission_id";
    return 1;
  }
  saveJson(outDir, "submit_result.json", doc);
  return pollCheck(nam, site, cookie, outDir, submissionId);
}

// 从应用会话读取 Cookie（--use-app-session）：
// %APPDATA%/AlgoIDE/algoide.db → session 表（provider_id=leetcode-cn）→ DPAPI 解密。
// 返回成功与否；cookieHeader/csrf 由调用方按 URL 计算。
bool loadAppSession(const QString& site, QByteArray* cookieOut, QByteArray* csrfOut) {
  alg::SqliteStore store;
  if (!store.open(alg::SqliteStore::defaultPath())) {
    qCritical().noquote() << "[app-session] 无法打开应用数据库:" << alg::SqliteStore::defaultPath();
    return false;
  }
  alg::SecureStorage secureStorage;
  alg::lc::LeetCodeSessionStore sessionStore(&secureStorage, &store);
  const QList<alg::lc::LeetCodeCookie> cookies = sessionStore.load();
  if (cookies.isEmpty()) {
    qCritical().noquote() << "[app-session] 应用无已保存会话（请先在 AlgoIDE 内登录）";
    return false;
  }
  const QUrl url(baseUrl(site));
  *cookieOut = alg::lc::cookieHeader(cookies, url);
  *csrfOut = csrfFromCookies(cookies, url);
  if (cookieOut->isEmpty()) {
    qCritical().noquote() << "[app-session] 会话存在但无适用于" << baseUrl(site) << "的 Cookie";
    return false;
  }
  qInfo().noquote() << "[app-session] 已从应用会话加载" << cookies.size() << "个 Cookie，"
                    << (csrfOut->isEmpty() ? "csrftoken 缺失" : "csrftoken 已提取");
  return true;
}

}  // namespace

int main(int argc, char* argv[]) {
  QCoreApplication app(argc, argv);
  QCoreApplication::setApplicationName("algoide-probe");
  QCoreApplication::setApplicationVersion("0.2.0");

  QCommandLineParser parser;
  parser.setApplicationDescription(
      "LeetCode 接口联调探测工具（TDD 6.2.2），输出供回填 6.2.1 契约表与生成 fixture");
  parser.addHelpOption();
  parser.addVersionOption();

  QCommandLineOption cookieOpt("cookie-file", "Cookie 原始字符串文件（可选，--anonymous 时忽略）",
                               "path");
  QCommandLineOption useAppSessionOpt("use-app-session",
                                      "读取 AlgoIDE 应用会话（DPAPI 解密），无需手动 Cookie");
  QCommandLineOption siteOpt("site", "站点 cn（默认）/ com", "site", "cn");
  QCommandLineOption anonymousOpt("anonymous", "匿名模式：跳过登录态校验（列表/详情接口可匿名）");
  QCommandLineOption listOpt("list", "拉取题目列表前 N 条（默认 10）", "n", "10");
  QCommandLineOption detailOpt("detail", "拉取题目详情（默认 two-sum）", "slug", "two-sum");
  QCommandLineOption submitOpt("submit", "真实提交该 slug 的题（慎用，会真判题）", "slug");
  QCommandLineOption checkOpt("check", "仅轮询已有提交的判题结果（不重新提交）", "submission_id");
  QCommandLineOption codeFileOpt("code-file", "提交代码来源文件（默认内置 Two Sum AC 解）", "path");
  QCommandLineOption outDirOpt("out-dir", "JSON 输出目录（默认 probe-out）", "dir", "probe-out");
  parser.addOption(cookieOpt);
  parser.addOption(useAppSessionOpt);
  parser.addOption(siteOpt);
  parser.addOption(anonymousOpt);
  parser.addOption(listOpt);
  parser.addOption(detailOpt);
  parser.addOption(submitOpt);
  parser.addOption(checkOpt);
  parser.addOption(codeFileOpt);
  parser.addOption(outDirOpt);
  parser.process(app);

  const QString cookiePath = parser.value(cookieOpt);
  const bool useAppSession = parser.isSet(useAppSessionOpt);
  const QString site = parser.value(siteOpt);
  const bool anonymous = parser.isSet(anonymousOpt);
  const int listN = parser.value(listOpt).toInt();
  const QString detailSlug = parser.value(detailOpt);
  const QString submitSlug = parser.value(submitOpt);
  const QString checkId = parser.value(checkOpt);
  const QString codeFile = parser.value(codeFileOpt);
  const QString outDir = parser.value(outDirOpt);

  if (site != "cn" && site != "com") {
    qCritical().noquote() << "--site 只能是 cn 或 com";
    return 1;
  }
  if (anonymous && !submitSlug.isEmpty()) {
    qCritical().noquote() << "--anonymous 不能与 --submit 同时使用";
    return 1;
  }
  if (!submitSlug.isEmpty() && !checkId.isEmpty()) {
    qCritical().noquote() << "--submit 与 --check 互斥";
    return 1;
  }
  if (!cookiePath.isEmpty() && useAppSession) {
    qCritical().noquote() << "--cookie-file 与 --use-app-session 互斥";
    return 1;
  }
  if (anonymous && useAppSession) {
    qCritical().noquote() << "--anonymous 不能与 --use-app-session 同时使用";
    return 1;
  }

  // 提交代码来源：--code-file → 文件内容；否则内置 Two Sum AC 解
  QString submitCode = QString::fromUtf8(kBuiltinTwoSum);
  if (!codeFile.isEmpty()) {
    QFile f(codeFile);
    if (!f.open(QIODevice::ReadOnly)) {
      qCritical().noquote() << "无法读取 --code-file:" << codeFile;
      return 1;
    }
    submitCode = QString::fromUtf8(f.readAll());
    f.close();
    if (submitCode.trimmed().isEmpty()) {
      qCritical().noquote() << "--code-file 内容为空:" << codeFile;
      return 1;
    }
    qInfo().noquote() << "提交代码已加载:" << codeFile << submitCode.size() << "字节";
  }

  // 加载 Cookie：--use-app-session（DPAPI 会话）> --cookie-file > 匿名
  QByteArray cookie;
  QByteArray csrf;
  if (useAppSession) {
    if (!loadAppSession(site, &cookie, &csrf)) return 1;
  } else if (!anonymous) {
    if (cookiePath.isEmpty()) {
      qCritical().noquote() << "缺少 --cookie-file（或改用 --use-app-session / --anonymous）";
      return 1;
    }
    QFile f(cookiePath);
    if (!f.open(QIODevice::ReadOnly)) {
      qCritical().noquote() << "无法读取 cookie 文件:" << cookiePath;
      return 1;
    }
    cookie = f.readAll().trimmed();
    f.close();
    if (cookie.isEmpty()) {
      qCritical().noquote() << "cookie 文件为空";
      return 1;
    }
    // 从 cookie 串提取 csrftoken（x-csrftoken 请求头）
    QRegularExpression re("(?:^|;\\s*)csrftoken=([^;]+)");
    csrf = re.match(QString::fromUtf8(cookie)).captured(1).toUtf8();
    qInfo().noquote() << "cookie 已加载:" << cookie.size() << "字节, 站点:" << site;
  } else {
    qInfo().noquote() << "匿名模式, 站点:" << site;
  }

  QNetworkAccessManager nam;
  int rc = 0;

  if (!anonymous) {
    rc = probeUserStatus(&nam, site, cookie, outDir);
    if (rc != 0) return rc;  // 未登录（rc=2）或失败（rc=1）
  } else {
    qInfo().noquote() << "[userStatus] 匿名模式跳过";
  }

  // --check：仅轮询已有提交，跳过列表/详情/提交
  if (!checkId.isEmpty()) {
    rc |= pollCheck(&nam, site, cookie, outDir, checkId);
    qInfo().noquote() << (rc == 0 ? "全部完成" : "有步骤失败");
    return rc;
  }

  if (listN > 0) rc |= probeList(&nam, site, cookie, outDir, listN);

  const QString questionId = probeDetail(&nam, site, cookie, outDir, detailSlug);
  rc |= questionId.isEmpty() ? 1 : 0;

  if (!submitSlug.isEmpty())
    rc |= probeSubmit(&nam, site, cookie, csrf, outDir, submitSlug, questionId, submitCode);

  qInfo().noquote() << (rc == 0 ? "全部完成" : "有步骤失败");
  return rc;
}
