#include "plugins/builtin/cpp_completion_engine.h"

#include <QHash>
#include <QRegularExpression>

#include <algorithm>

#include "plugins/builtin/cpp_tokens.h"

namespace alg::editor {

namespace {

constexpr int kMinDocumentWord = 3;  // 文档标识符最短长度（过短噪音大）

// kind → 排序权重（小者优先）：关键字 > 类型 > 常量 > 成员 > 函数 > 变量
int kindWeight(const QString& kind) {
  if (kind == QLatin1String("keyword")) return 0;
  if (kind == QLatin1String("type")) return 1;
  if (kind == QLatin1String("constant")) return 2;
  if (kind == QLatin1String("member")) return 3;
  if (kind == QLatin1String("function")) return 4;
  return 5;  // variable / snippet / 未知
}

bool candidateLess(const CompletionCandidate& a, const CompletionCandidate& b,
                   const QString& prefix) {
  const bool aExact = a.display.startsWith(prefix);
  const bool bExact = b.display.startsWith(prefix);
  if (aExact != bExact) return aExact;  // 精确大小写匹配优先
  const int aKind = kindWeight(a.kind);
  const int bKind = kindWeight(b.kind);
  if (aKind != bKind) return aKind < bKind;
  if (a.text.size() != b.text.size()) return a.text.size() < b.text.size();
  return a.text < b.text;
}

void pushUnique(QVector<CompletionCandidate>& out, const CompletionCandidate& c) {
  // 同文本去重：kind 权重更小者胜出（如关键字覆盖文档同名标识符）。
  for (CompletionCandidate& existing : out) {
    if (existing.text == c.text) {
      if (kindWeight(c.kind) < kindWeight(existing.kind)) existing = c;
      return;
    }
  }
  out << c;
}

bool isIdentifierChar(QChar ch) {
  return ch.isLetterOrNumber() || ch == QLatin1Char('_');
}

}  // namespace

CppCompletionEngine::Context CppCompletionEngine::analyzeContext(const QString& text,
                                                                 int cursorPos) {
  Context ctx;
  int pos = qBound(0, cursorPos, text.size());
  int i = pos;

  // 1) 光标前标识符 = 前缀
  int tokenStart = i;
  while (tokenStart > 0 && isIdentifierChar(text.at(tokenStart - 1))) --tokenStart;
  ctx.prefix = text.mid(tokenStart, i - tokenStart);
  i = tokenStart;

  // 2) 跳过空白
  while (i > 0 && text.at(i - 1).isSpace()) --i;

  // 3) 限定前缀 "xxx::"（如 std::）
  if (i >= 2 && text.at(i - 1) == QLatin1Char(':') && text.at(i - 2) == QLatin1Char(':')) {
    i -= 2;
    int qStart = i;
    while (qStart > 0 && isIdentifierChar(text.at(qStart - 1))) --qStart;
    ctx.qualifier = text.mid(qStart, i - qStart);
  }

  // 4) 成员访问 ".", "->"
  if (i >= 1 && text.at(i - 1) == QLatin1Char('.')) {
    ctx.memberAccess = true;
  } else if (i >= 2 && text.at(i - 1) == QLatin1Char('>') && text.at(i - 2) == QLatin1Char('-')) {
    ctx.memberAccess = true;
  }
  return ctx;
}

QVector<CompletionCandidate> CppCompletionEngine::complete(const QString& fullText,
                                                           int cursorPos, int limit) {
  const Context ctx = analyzeContext(fullText, cursorPos);
  const QString prefix = ctx.prefix;

  QVector<CompletionCandidate> candidates;

  const auto addTable = [&](const QStringList& table, const QString& kind) {
    for (const QString& word : table) {
      if (!word.startsWith(prefix, Qt::CaseInsensitive)) continue;
      CompletionCandidate c;
      c.text = word;
      c.display = word;
      c.kind = kind;
      pushUnique(candidates, c);
    }
  };

  // std:: 限定 → std 成员 + 类型
  if (ctx.qualifier == QLatin1String("std")) {
    addTable(cpp::stdMembers(), QStringLiteral("member"));
    for (const QString& t : cpp::types()) {
      if (t == QLatin1String("string") || t == QLatin1String("vector") ||
          t == QLatin1String("map") || t == QLatin1String("set") ||
          t == QLatin1String("unordered_map") || t == QLatin1String("unordered_set") ||
          t == QLatin1String("pair") || t == QLatin1String("array") ||
          t == QLatin1String("queue") || t == QLatin1String("stack") ||
          t == QLatin1String("deque") || t == QLatin1String("list") ||
          t == QLatin1String("tuple") || t == QLatin1String("optional") ||
          t == QLatin1String("variant") || t == QLatin1String("shared_ptr") ||
          t == QLatin1String("unique_ptr") || t == QLatin1String("function") ||
          t == QLatin1String("priority_queue") || t == QLatin1String("stringstream") ||
          t == QLatin1String("forward_list") || t == QLatin1String("multimap") ||
          t == QLatin1String("multiset")) {
        addTable({t}, QStringLiteral("type"));
      }
    }
  } else if (ctx.memberAccess) {
    // 成员访问：容器成员；检测到 LeetCode 结构时补充其成员
    addTable(cpp::containerMembers(), QStringLiteral("member"));
    for (const QString& needle : {QStringLiteral("ListNode"), QStringLiteral("TreeNode"),
                                  QStringLiteral("Node")}) {
      if (fullText.contains(needle)) {
        addTable(cpp::lcMembers(), QStringLiteral("member"));
        break;
      }
    }
    // 文档标识符也可作为成员兜底（结构体成员 / 全局函数名）
    for (const CompletionCandidate& c : collectFromDocument(fullText)) {
      if (!c.text.startsWith(prefix, Qt::CaseInsensitive)) continue;
      pushUnique(candidates, c);
    }
  } else {
    // 普通前缀：关键字 / 类型 / 常量 / 文档标识符
    addTable(cpp::keywords(), QStringLiteral("keyword"));
    addTable(cpp::types(), QStringLiteral("type"));
    addTable(cpp::constants(), QStringLiteral("constant"));
    for (const CompletionCandidate& c : collectFromDocument(fullText)) {
      if (!c.text.startsWith(prefix, Qt::CaseInsensitive)) continue;
      pushUnique(candidates, c);
    }
  }

  std::stable_sort(candidates.begin(), candidates.end(),
                   [&prefix](const CompletionCandidate& a, const CompletionCandidate& b) {
                     return candidateLess(a, b, prefix);
                   });
  if (candidates.size() > limit) candidates.resize(limit);
  return candidates;
}

QVector<CompletionCandidate> CppCompletionEngine::filterAndSort(
    QVector<CompletionCandidate> candidates, const QString& prefix, int limit) {
  QVector<CompletionCandidate> result;
  for (const CompletionCandidate& c : candidates) {
    if (!c.display.startsWith(prefix, Qt::CaseInsensitive)) continue;
    pushUnique(result, c);
  }
  std::stable_sort(result.begin(), result.end(),
                   [&prefix](const CompletionCandidate& a, const CompletionCandidate& b) {
                     return candidateLess(a, b, prefix);
                   });
  if (result.size() > limit) result.resize(limit);
  return result;
}

QVector<CompletionCandidate> CppCompletionEngine::collectFromDocument(
    const QString& fullText) {
  QHash<QString, int> counts;
  QHash<QString, bool> isFunction;
  static const QRegularExpression identRe(QStringLiteral(R"([A-Za-z_][A-Za-z0-9_]*)"));

  QRegularExpressionMatchIterator it = identRe.globalMatch(fullText);
  while (it.hasNext()) {
    const QRegularExpressionMatch m = it.next();
    const QString word = m.captured();
    if (word.size() < kMinDocumentWord) continue;
    if (cpp::keywords().contains(word) || cpp::types().contains(word) ||
        cpp::constants().contains(word))
      continue;
    counts[word] += 1;
    // 其后（可含空白）紧跟 '(' → 函数
    int j = m.capturedEnd();
    while (j < fullText.size() && fullText.at(j).isSpace()) ++j;
    if (j < fullText.size() && fullText.at(j) == QLatin1Char('(')) isFunction[word] = true;
  }

  QVector<CompletionCandidate> result;
  result.reserve(counts.size());
  for (auto it = counts.begin(); it != counts.end(); ++it) {
    CompletionCandidate c;
    c.text = it.key();
    c.display = it.key();
    c.kind = isFunction.value(it.key()) ? QStringLiteral("function")
                                        : QStringLiteral("variable");
    if (it.value() > 1) c.detail = QStringLiteral("×%1").arg(it.value());
    result << c;
  }
  return result;
}

}  // namespace alg::editor
