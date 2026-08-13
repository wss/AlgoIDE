#include "providers/leetcode/leetcode_dto.h"

#include <QJsonArray>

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
    t.translatedName = safeString(o, "translatedName");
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
  const QStringList blocks = extractPreBlocks(html);
  for (const QString& block : blocks) {
    static const QRegularExpression outputRe(
        QStringLiteral("(?m)^\\s*Output\\s*:\\s*(.+)$"));
    const QRegularExpressionMatch m = outputRe.match(block);
    // 只收录含 Output 行的 <pre> 块，避免非示例块（如输入格式说明）破坏对齐
    if (m.hasMatch()) outputs << m.captured(1).trimmed();
  }
  return outputs;
}

}  // namespace

QJsonObject graphqlData(const QJsonObject& root) {
  return root.value("data").toObject();
}

ProblemListPage parseProblemList(const QJsonObject& data) {
  ProblemListPage page;
  const QJsonObject list = data.value("problemsetQuestionList").toObject();
  // 联调回填（2026-08-12 leetcode.cn）：真实 schema 为 total / frontendQuestionId；
  // 保留 totalNum / questionFrontendId 兜底兼容旧基线。
  page.totalNum = list.value("total").toInt(list.value("totalNum").toInt());
  const QJsonArray questions = list.value("questions").toArray();
  page.problems.reserve(questions.size());
  for (const auto& v : questions) {
    const QJsonObject o = v.toObject();
    Problem p;
    p.frontendId = safeString(o, "frontendQuestionId");
    if (p.frontendId.isEmpty()) p.frontendId = safeString(o, "questionFrontendId");
    p.title = safeString(o, "title");
    p.titleSlug = safeString(o, "titleSlug");
    p.difficulty = safeString(o, "difficulty").toLower();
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

}  // namespace alg::lc
