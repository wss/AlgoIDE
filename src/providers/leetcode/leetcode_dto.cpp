#include "providers/leetcode/leetcode_dto.h"

#include <QJsonArray>
#include <QJsonDocument>

namespace alg::lc {

namespace {

QString safeString(const QJsonObject& o, const char* key) {
  return o.value(QLatin1String(key)).toString();
}

int safeInt(const QJsonObject& o, const char* key) {
  return o.value(QLatin1String(key)).toInt();
}

QVector<ProblemTag> parseTags(const QJsonArray& arr) {
  QVector<ProblemTag> tags;
  tags.reserve(arr.size());
  for (const auto& v : arr) {
    const QJsonObject o = v.toObject();
    ProblemTag t;
    t.slug = safeString(o, "slug");
    t.name = safeString(o, "name");
    // 列表接口字段为 nameTranslated（联调回填 2026-08-14）；questionData 用 translatedName。
    t.translatedName = safeString(o, "nameTranslated");
    if (t.translatedName.isEmpty()) t.translatedName = safeString(o, "translatedName");
    tags.push_back(std::move(t));
  }
  return tags;
}

// --- 示例输出解析（M3，TDD 6.2.1 联调回填点） ---
// 题面 HTML 的每个示例块位于 <pre> 内，形如：
//   <strong>Input:</strong> ...
//   <strong>Output:</strong> ...     ← 期望输出所在行
//   <strong>Explanation:</strong> ...
// 规则：取每个含 "Output:" 的 <pre> 块的纯文本中 "Output:" 行的剩余部分。
// 输入组来自 exampleTestcaseList（数组），输出按块顺序对齐；数量不齐时缺省为空。

QString htmlToPlainText(QString text) {
  static const QRegularExpression tagRe(QStringLiteral("<[^>]*>"));
  text.replace(QRegularExpression(QStringLiteral("<br\\s*/?>")), QStringLiteral("\n"));
  text.replace(tagRe, QString());
  text.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
  text.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
  text.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
  text.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
  text.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
  return text;
}

QStringList extractPreBlocks(const QString& html) {
  QStringList blocks;
  const QRegularExpression preRe(
      QStringLiteral("<pre[^>]*>(.*?)</pre>"),
      QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
  QRegularExpressionMatchIterator it = preRe.globalMatch(html);
  while (it.hasNext()) {
    const QRegularExpressionMatch m = it.next();
    blocks << htmlToPlainText(m.captured(1)).trimmed();
  }
  return blocks;
}

QStringList parseExampleOutputs(const QString& html) {
  QStringList outputs;
  if (html.isEmpty()) return outputs;
  static const QRegularExpression outputLineRe(
      QStringLiteral("^\\s*Output\\s*:\\s*(.*)$"));
  // 下一个"大写标签行"（Explanation:/Constraints:/Note:/Input: 等）：
  // 行首为大写字母、由字母/空格组成的词后跟冒号。
  static const QRegularExpression labelLineRe(
      QStringLiteral("^\\s*[A-Z][A-Za-z]*(\\s+[A-Za-z]+)*\\s*:\\s*"));
  const QStringList blocks = extractPreBlocks(html);
  for (const QString& block : blocks) {
    const QStringList lines = block.split(QLatin1Char('\n'));
    for (int i = 0; i < lines.size(); ++i) {
      const QRegularExpressionMatch m = outputLineRe.match(lines.at(i));
      // 只收录含 Output 行的 <pre> 块，避免非示例块（如输入格式说明）破坏对齐
      if (!m.hasMatch()) continue;
      // 收集 "Output:" 行剩余内容，直至下一个大写标签行或块结束；多行以换行连接。
      QStringList outLines;
      outLines << m.captured(1).trimmed();
      for (int j = i + 1; j < lines.size(); ++j) {
        const QString raw = lines.at(j);
        const QString next = raw.trimmed();
        if (next.isEmpty()) continue;           // 跳过标签间空行
        if (labelLineRe.match(raw).hasMatch()) break;  // 下一个标签行 → 停止收集
        outLines << next;
      }
      // 去除末尾空串（部分题面 Output 行后紧跟空行）
      while (!outLines.isEmpty() && outLines.last().isEmpty()) outLines.removeLast();
      outputs << outLines.join(QLatin1Char('\n'));
      break;  // 每个 <pre> 块只取一个 Output
    }
  }
  return outputs;
}

}  // namespace

QJsonObject graphqlData(const QJsonObject& root) {
  return root.value("data").toObject();
}

QString graphqlErrorSummary(const QJsonObject& root) {
  const QJsonArray errors = root.value(QStringLiteral("errors")).toArray();
  QStringList messages;
  for (const QJsonValue& value : errors) {
    const QString message = value.toObject().value(QStringLiteral("message")).toString().trimmed();
    if (!message.isEmpty()) messages << message.left(240);
    if (messages.size() == 3) break;
  }
  if (errors.size() > messages.size()) messages << QStringLiteral("…");
  return messages.join(QStringLiteral(" | "));
}

ProblemListPage parseProblemList(const QJsonObject& data) {
  ProblemListPage page;
  const QJsonObject list = data.value("problemsetQuestionList").toObject();
  // 联调回填（2026-08-12 leetcode.cn）：真实 schema 为 total / frontendQuestionId；
  // 保留 totalNum / questionFrontendId 兜底兼容旧基线。
  page.totalNum = list.value("total").toInt(list.value("totalNum").toInt());
  // 分页标志（仅日志参考，终止条件仍以 skip>=total 为准）。
  page.hasMore = list.value("hasMore").toBool();
  const QJsonArray questions = list.value("questions").toArray();
  page.problems.reserve(questions.size());
  for (const auto& v : questions) {
    const QJsonObject o = v.toObject();
    Problem p;
    p.frontendId = safeString(o, "frontendQuestionId");
    if (p.frontendId.isEmpty()) p.frontendId = safeString(o, "questionFrontendId");
    p.title = safeString(o, "title");
    // 联调回填（2026-08-14 leetcode.cn）：列表中文标题字段为 titleCn（PRD 8.1 V1.4）；
    // leetcode.com 无此字段（空 → UI 回退英文标题）。
    p.titleCn = safeString(o, "titleCn");
    if (p.titleCn.isEmpty()) p.titleCn = safeString(o, "translatedTitle");
    p.titleSlug = safeString(o, "titleSlug");
    p.difficulty = safeString(o, "difficulty").toLower();
    // 做题状态：值 "AC"/"NOT_STARTED"/"TRIED"；null 或缺失记空串（列表右侧 ✅ 标记）。
    const QJsonValue statusVal = o.value("status");
    p.status = statusVal.isString() ? statusVal.toString() : QString();
    // 保留服务端会员标记，由缓存与服务层按社区版边界保守阻断。
    p.paidOnly = o.value("paidOnly").toBool();
    p.tags = parseTags(o.value("topicTags").toArray());
    page.problems.push_back(std::move(p));
  }
  return page;
}

ProblemDetail parseQuestionDetail(const QJsonObject& data) {
  const QJsonObject q = data.value("question").toObject();
  ProblemDetail d;
  d.questionId = safeString(q, "questionId");
  d.frontendId = safeString(q, "questionFrontendId");
  d.title = safeString(q, "title");
  d.titleSlug = safeString(q, "titleSlug");
  d.translatedTitle = safeString(q, "translatedTitle");
  d.difficulty = safeString(q, "difficulty").toLower();
  // QuestionNode 的会员字段为 isPaidOnly；兼容早期 fixture 的 paidOnly（列表仍用后者）。
  d.paidOnly = q.value("isPaidOnly").toBool(q.value("paidOnly").toBool());
  d.content = safeString(q, "content");
  d.translatedContent = safeString(q, "translatedContent");
  d.sampleTestCase = safeString(q, "sampleTestCase");
  d.metaData = safeString(q, "metaData");
  d.tags = parseTags(q.value("topicTags").toArray());

  // 示例用例（M3，AC-05）：输入来自 exampleTestcaseList，输出从题面 HTML 解析。
  // 联调回填（2026-08-xx）：leetcode.cn questionData 提供 exampleTestcaseList 字符串数组；
  // 期望输出不在 GraphQL 字段中，需从 content 的 <pre> 块 "Output:" 行提取。
  {
    QVector<QString> inputs;
    const QJsonArray exampleList = q.value("exampleTestcaseList").toArray();
    for (const auto& v : exampleList) inputs.push_back(v.toString());
    if (inputs.isEmpty() && !d.sampleTestCase.isEmpty()) inputs.push_back(d.sampleTestCase);
    const QString html = d.content.isEmpty() ? d.translatedContent : d.content;
    const QStringList outputs = parseExampleOutputs(html);
    d.examples.reserve(inputs.size());
    for (int i = 0; i < inputs.size(); ++i) {
      ProblemExample ex;
      ex.input = inputs.at(i);
      ex.output = i < outputs.size() ? outputs.at(i) : QString();
      d.examples.push_back(std::move(ex));
    }
  }

  const QJsonArray snippets = q.value("codeSnippets").toArray();
  d.codeSnippets.reserve(snippets.size());
  for (const auto& v : snippets) {
    const QJsonObject so = v.toObject();
    CodeSnippet s;
    s.lang = safeString(so, "lang");
    s.langSlug = safeString(so, "langSlug");
    s.code = safeString(so, "code");
    d.codeSnippets.push_back(std::move(s));
  }
  return d;
}

UserStatusDto parseUserStatus(const QJsonObject& data) {
  const QJsonObject u = data.value("userStatus").toObject();
  UserStatusDto d;
  d.isSignedIn = u.value("isSignedIn").toBool(false);
  d.username = safeString(u, "username");
  d.realName = safeString(u, "realName");
  d.userSlug = safeString(u, "userSlug");
  d.avatar = safeString(u, "avatar");
  return d;
}

QString UserStatusDto::displayName() const {
  const QString nick = realName.trimmed();
  if (!nick.isEmpty()) return nick;
  if (!username.isEmpty()) return username;
  return userSlug;
}

UserPublicProfileDto parseUserPublicProfile(const QJsonObject& data) {
  UserPublicProfileDto d;
  QJsonObject profile = data.value("userProfilePublicProfile").toObject().value("profile").toObject();
  if (profile.isEmpty())
    profile = data.value("matchedUser").toObject().value("profile").toObject();
  d.realName = safeString(profile, "realName");
  d.avatar = safeString(profile, "userAvatar");
  if (d.avatar.isEmpty()) d.avatar = safeString(profile, "avatar");
  d.userSlug = safeString(profile, "userSlug");
  return d;
}

SubmitResponse parseSubmitResponse(const QJsonObject& obj) {
  SubmitResponse r;
  // 联调回填（2026-08-13 leetcode.cn 真实提交）：submission_id 为 JSON 数字（如 742108287），
  // 非基线假设的字符串；两种形态都兼容。
  const QJsonValue v = obj.value(QLatin1String("submission_id"));
  if (v.isDouble())
    r.submissionId = QString::number(v.toVariant().toLongLong());
  else
    r.submissionId = v.toString();
  r.ok = !r.submissionId.isEmpty();
  return r;
}

JudgeResult parseJudgeResult(const QJsonObject& obj) {
  JudgeResult r;
  r.state = safeString(obj, "state");
  r.statusMsg = safeString(obj, "status_msg");
  r.statusCode = safeInt(obj, "status_code");
  r.totalCorrect = safeInt(obj, "total_correct");
  r.totalTestcases = safeInt(obj, "total_testcases");
  r.statusRuntime = safeString(obj, "status_runtime");
  // 联调回填（2026-08-13 leetcode.cn 真实判题）：memory 为字节数字（如 15108000），
  // 人类可读文案在 status_memory（"14.8 MB"）；基线假设的字符串形态仍兼容（leetcode.com）。
  r.memory = safeString(obj, "status_memory");
  if (r.memory.isEmpty()) {
    const QJsonValue mem = obj.value(QLatin1String("memory"));
    if (mem.isDouble())
      r.memory = QStringLiteral("%1 MB").arg(mem.toVariant().toLongLong() / 1048576.0, 0, 'f', 1);
    else
      r.memory = mem.toString();
  }
  r.codeOutput = safeString(obj, "code_output");
  r.codeAnswer = safeString(obj, "code_answer");
  r.runtimeError = safeString(obj, "runtime_error");
  r.compileError = safeString(obj, "compile_error");
  r.done = (r.state == "SUCCESS");
  return r;
}

Problem parseQuestionSummary(const QJsonObject& data) {
  const QJsonObject q = data.value("question").toObject();
  Problem p;
  p.frontendId = safeString(q, "questionFrontendId");
  p.title = safeString(q, "title");
  p.titleCn = safeString(q, "translatedTitle");
  if (p.titleCn.isEmpty()) p.titleCn = safeString(q, "titleCn");
  p.titleSlug = safeString(q, "titleSlug");
  p.difficulty = safeString(q, "difficulty").toLower();
  p.paidOnly = q.value("isPaidOnly").toBool(q.value("paidOnly").toBool());
  p.tags = parseTags(q.value("topicTags").toArray());
  return p;
}

ProblemStatusPage parseStatusPage(const QJsonDocument& doc) {
  ProblemStatusPage page;
  if (doc.isNull() || !doc.isObject()) return page;  // ok=false
  const QJsonObject root = doc.object();
  const QJsonValue pairs = root.value(QLatin1String("stat_status_pairs"));
  if (!pairs.isArray()) return page;
  page.totalNum = safeInt(root, "num_total");
  const QJsonArray arr = pairs.toArray();
  page.items.reserve(arr.size());
  for (const QJsonValue& v : arr) {
    if (!v.isObject()) continue;
    const QJsonObject obj = v.toObject();
    const QJsonObject stat = obj.value(QLatin1String("stat")).toObject();
    if (stat.value(QLatin1String("question__hide")).toBool()) continue;
    ProblemStatusItem item;
    item.frontendId = safeString(stat, "frontend_question_id");
    item.titleSlug = safeString(stat, "question__title_slug");
    item.title = safeString(stat, "question__title");
    if (item.frontendId.isEmpty()) continue;
    // status：登录后为 "ac"/"notac"/null；匿名恒空。映射与列表契约一致（TDD 6.2.1）。
    const QString raw = safeString(obj, "status").toLower();
    if (raw == QLatin1String("ac"))
      item.status = QStringLiteral("AC");
    else if (raw == QLatin1String("notac"))
      item.status = QStringLiteral("TRIED");
    const int level = obj.value(QLatin1String("difficulty")).toObject().value(QLatin1String("level")).toInt();
    if (level == 1)
      item.difficulty = QStringLiteral("easy");
    else if (level == 2)
      item.difficulty = QStringLiteral("medium");
    else if (level == 3)
      item.difficulty = QStringLiteral("hard");
    item.paidOnly = obj.value(QLatin1String("paid_only")).toBool();
    page.items.push_back(std::move(item));
  }
  page.ok = true;
  return page;
}

}  // namespace alg::lc
