// leetcode_probe：LeetCode 接口联调探测工具（TDD 6.2.2 工作包）。
// 用于验证 TDD 6.2.1 基线契约，输出 JSON 供回填契约表与生成测试 fixture。
//
// 用法：
//   algoide-probe --cookie-file cookies.txt --site cn [--list 10] [--detail two-sum] [--submit
//   two-sum]
// 说明：
//   --cookie-file 必填：浏览器 DevTools → Application → Cookies 里任意域名的 Cookie 原始字符串。
//   --site cn|com  默认 cn。
//   --list N       拉取题目列表前 N 条，输出 problemset_list.json。
//   --detail slug  拉取题目详情，输出 question_detail.json（默认 two-sum）。
//   --submit slug  真实提交一次（会真实判题！慎用，默认不提交），输出 submit_result.json。
//   所有 JSON 输出到当前目录（或 --out-dir 指定目录），文件名与 TDD 6.2.1 契约条目对应。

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

namespace {

const char* kUserAgent =
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/124.0.0.0 Safari/537.36";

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
  const int total = list.value("totalNum").toInt();
  const auto questions = list.value("questions").toArray();
  qInfo().noquote() << "[list] totalNum =" << total << ", 返回" << questions.size() << "条";
  for (int i = 0; i < questions.size(); ++i) {
    auto q = questions.at(i).toObject();
    qInfo().noquote() << "  #" << q.value("questionFrontendId").toString()
                      << q.value("titleSlug").toString() << "[" << q.value("difficulty").toString()
                      << "]";
  }
  saveJson(outDir, "problemset_list.json", doc);
  return 0;
}

// questionData：题目详情（TDD 6.2.1.3），返回 questionId（供提交用）
QString probeDetail(QNetworkAccessManager* nam, const QString& site, const QByteArray& cookie,
                    const QString& outDir, const QString& slug) {
  QJsonObject query{
      {"operationName", "questionData"},
      {"variables", QJsonObject{{"titleSlug", slug}}},
      {"query",
       "query questionData($titleSlug: String!) { question(titleSlug: $titleSlug) { "
       "questionId questionFrontendId title titleSlug translatedTitle difficulty "
       "content translatedContent sampleTestCase metaData codeSnippets { lang langSlug code } "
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
  saveJson(outDir, "question_detail.json", doc);
  return questionId;
}

// submit：真实提交 + 轮询判题（TDD 6.2.1.4 / 6.2.1.5，仅 --submit 时执行）
int probeSubmit(QNetworkAccessManager* nam, const QString& site, const QByteArray& cookie,
                const QString& outDir, const QString& slug, const QString& questionId) {
  if (questionId.isEmpty()) {
    qWarning().noquote() << "[submit] 缺 questionId，跳过";
    return 1;
  }
  QJsonObject submitBody{
      {"lang", "cpp"},
      {"question_id", questionId},
      {"typed_code",
       "class Solution {\npublic:\n"
       "    vector<int> twoSum(vector<int>& nums, int target) {\n"
       "        unordered_map<int, int> idx;\n"
       "        for (int i = 0; i < (int)nums.size(); ++i) {\n"
       "            if (idx.count(target - nums[i])) return {idx[target - nums[i]], i};\n"
       "            idx[nums[i]] = i;\n"
       "        }\n"
       "        return {};\n"
       "    }\n"
       "};\n"}};
  // 从 cookie 提取 csrftoken
  QRegularExpression re("(?:^|;\\s*)csrftoken=([^;]+)");
  const QByteArray csrf = re.match(QString::fromUtf8(cookie)).captured(1).toUtf8();
  qInfo().noquote() << "[submit] 提交" << slug << "(questionId=" << questionId << ")...";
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
  const QString submissionId = doc.object().value("submission_id").toString();
  qInfo().noquote() << "[submit] submission_id =" << submissionId;
  saveJson(outDir, "submit_result.json", doc);

  // 轮询判题结果（submission check，TDD 6.2.1.5）
  for (int i = 0; i < 30; ++i) {
    QThread::msleep(2000);
    auto cr =
        getJson(nam, baseUrl(site) + "/submissions/detail/" + submissionId + "/check/", cookie);
    if (!cr.error.isEmpty() || cr.httpStatus != 200) {
      qWarning().noquote() << "[check] 失败" << cr.httpStatus << cr.error;
      return 1;
    }
    auto cdoc = parseBody(cr.body, &err);
    if (cdoc.isNull()) {
      qWarning().noquote() << "[check]" << err;
      return 1;
    }
    const QString state = cdoc.object().value("state").toString();
    const QString statusMsg = cdoc.object().value("status_msg").toString();
    qInfo().noquote() << "[check] 第" << i + 1 << "次轮询 state =" << state
                      << " status_msg =" << statusMsg;
    if (state == "SUCCESS") {
      saveJson(outDir, "check_result.json", cdoc);
      return 0;
    }
  }
  qWarning().noquote() << "[check] 30 次轮询仍未出结果";
  return 1;
}

}  // namespace

int main(int argc, char* argv[]) {
  QCoreApplication app(argc, argv);
  QCoreApplication::setApplicationName("algoide-probe");
  QCoreApplication::setApplicationVersion("0.1.0");

  QCommandLineParser parser;
  parser.setApplicationDescription(
      "LeetCode 接口联调探测工具（TDD 6.2.2），输出供回填 6.2.1 契约表与生成 fixture");
  parser.addHelpOption();
  parser.addVersionOption();

  QCommandLineOption cookieOpt("cookie-file", "Cookie 原始字符串文件（可选，--anonymous 时忽略）",
                               "path");
  QCommandLineOption siteOpt("site", "站点 cn（默认）/ com", "site", "cn");
  QCommandLineOption anonymousOpt("anonymous", "匿名模式：跳过登录态校验（列表/详情接口可匿名）");
  QCommandLineOption listOpt("list", "拉取题目列表前 N 条（默认 10）", "n", "10");
  QCommandLineOption detailOpt("detail", "拉取题目详情（默认 two-sum）", "slug", "two-sum");
  QCommandLineOption submitOpt("submit", "真实提交该 slug 的题（慎用，会真判题）", "slug");
  QCommandLineOption outDirOpt("out-dir", "JSON 输出目录（默认 probe-out）", "dir", "probe-out");
  parser.addOption(cookieOpt);
  parser.addOption(siteOpt);
  parser.addOption(anonymousOpt);
  parser.addOption(listOpt);
  parser.addOption(detailOpt);
  parser.addOption(submitOpt);
  parser.addOption(outDirOpt);
  parser.process(app);

  const QString cookiePath = parser.value(cookieOpt);
  const QString site = parser.value(siteOpt);
  const bool anonymous = parser.isSet(anonymousOpt);
  const int listN = parser.value(listOpt).toInt();
  const QString detailSlug = parser.value(detailOpt);
  const QString submitSlug = parser.value(submitOpt);
  const QString outDir = parser.value(outDirOpt);

  if (site != "cn" && site != "com") {
    qCritical().noquote() << "--site 只能是 cn 或 com";
    return 1;
  }
  if (anonymous && !submitSlug.isEmpty()) {
    qCritical().noquote() << "--anonymous 不能与 --submit 同时使用";
    return 1;
  }

  // 加载 Cookie（--anonymous 时跳过）
  QByteArray cookie;
  if (!anonymous) {
    if (cookiePath.isEmpty()) {
      qCritical().noquote() << "缺少 --cookie-file（或改用 --anonymous 匿名模式）";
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

  if (listN > 0) rc |= probeList(&nam, site, cookie, outDir, listN);

  const QString questionId = probeDetail(&nam, site, cookie, outDir, detailSlug);
  rc |= questionId.isEmpty() ? 1 : 0;

  if (!submitSlug.isEmpty()) rc |= probeSubmit(&nam, site, cookie, outDir, submitSlug, questionId);

  qInfo().noquote() << (rc == 0 ? "全部完成" : "有步骤失败");
  return rc;
}
