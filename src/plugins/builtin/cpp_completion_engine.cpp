#include "plugins/builtin/cpp_completion_engine.h"

#include <QHash>
#include <QRegularExpression>

#include <algorithm>

#include "plugins/builtin/cpp_tokens.h"

namespace alg::editor {

namespace {

constexpr int kMinDocumentWord = 3;  // 文档标识符最短长度（过短噪音大）
constexpr int kMinFuzzyPrefix = 3;   // 前缀 ≥3 字符才启用模糊匹配（避免噪音）

// kind → 排序权重（小者优先）：片段 > 关键字 > 类型 > 常量 > 成员 > 函数 > 变量
int kindWeight(const QString& kind) {
  if (kind == QLatin1String("snippet")) return 0;
  if (kind == QLatin1String("keyword")) return 1;
  if (kind == QLatin1String("type")) return 2;
  if (kind == QLatin1String("constant")) return 3;
  if (kind == QLatin1String("member")) return 4;
  if (kind == QLatin1String("function")) return 5;
  return 6;  // variable / 未知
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
  // 同文本去重：kind 权重更小者胜出（如关键字覆盖文档同名标识符）；
  // 代码片段与关键字/标识符同 display 时（如 while），片段优先（neovim 习惯）。
  for (CompletionCandidate& existing : out) {
    const bool sameText = existing.text == c.text;
    const bool sameDisplay = existing.display == c.display;
    if (sameText || (sameDisplay && (c.kind == QLatin1String("snippet") ||
                                     existing.kind == QLatin1String("snippet")))) {
      if (kindWeight(c.kind) < kindWeight(existing.kind)) existing = c;
      return;
    }
  }
  out << c;
}

bool isIdentifierChar(QChar ch) {
  return ch.isLetterOrNumber() || ch == QLatin1Char('_');
}

// 前缀是否为 display 的子序列（大小写不敏感）——模糊匹配兜底
bool isSubsequence(const QString& prefix, const QString& display) {
  int p = 0;
  for (int i = 0; i < display.size() && p < prefix.size(); ++i) {
    if (display.at(i).toLower() == prefix.at(p).toLower()) ++p;
  }
  return p == prefix.size();
}

// 光标是否处于注释/字符串内（此时不应给出补全，neovim 行为一致）。
// 线性扫描到光标位置，跟踪 // 注释、/* */ 块注释、双引号/单引号字符串状态。
bool isInsideStringOrComment(const QString& text, int cursorPos) {
  const int pos = qBound(0, cursorPos, text.size());
  enum State { Code, LineComment, BlockComment, String, CharLiteral };
  State state = Code;
  QChar stringQuote;
  for (int i = 0; i < pos; ++i) {
    const QChar ch = text.at(i);
    const QChar next = i + 1 < text.size() ? text.at(i + 1) : QChar();
    switch (state) {
      case Code:
        if (ch == QLatin1Char('/') && next == QLatin1Char('/')) {
          state = LineComment;
          ++i;
        } else if (ch == QLatin1Char('/') && next == QLatin1Char('*')) {
          state = BlockComment;
          ++i;
        } else if (ch == QLatin1Char('"') || ch == QLatin1Char('\'')) {
          state = ch == QLatin1Char('"') ? String : CharLiteral;
          stringQuote = ch;
        }
        break;
      case LineComment:
        if (ch == QLatin1Char('\n')) state = Code;
        break;
      case BlockComment:
        if (ch == QLatin1Char('*') && next == QLatin1Char('/')) {
          state = Code;
          ++i;
        }
        break;
      case String:
      case CharLiteral:
        if (ch == QLatin1Char('\\')) {
          ++i;  // 转义字符
        } else if (ch == stringQuote) {
          state = Code;
        }
        break;
    }
  }
  return state == LineComment || state == BlockComment || state == String ||
         state == CharLiteral;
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
  // 注释/字符串内不补全（neovim 行为一致），避免噪音
  if (isInsideStringOrComment(fullText, cursorPos)) return {};

  const Context ctx = analyzeContext(fullText, cursorPos);
  const QString prefix = ctx.prefix;

  QVector<CompletionCandidate> candidates;

  // 注意：这里不按前缀预过滤——全部候选进池，由 filterAndSort 统一做
  // 严格前缀匹配 + 模糊（子序列）兜底（M4 补全增强）。
  const auto addTable = [&](const QStringList& table, const QString& kind) {
    for (const QString& word : table) {
      CompletionCandidate c;
      c.text = word;
      c.display = word;
      c.kind = kind;
      pushUnique(candidates, c);
    }
  };

  const auto addSnippets = [&]() {
    for (const cpp::SnippetDef& s : cpp::snippets()) {
      CompletionCandidate c;
      c.text = s.text;
      c.display = s.trigger;
      c.kind = QStringLiteral("snippet");
      c.detail = s.detail;
      // $0 占位符 → 接受后光标位置（编辑器按 offset 定位）
      const int marker = c.text.indexOf(QStringLiteral("$0"));
      if (marker >= 0) {
        c.text.remove(marker, 2);
        c.cursorOffset = marker;
      }
      pushUnique(candidates, c);
    }
  };

  const auto addLibrary = [&]() {
    for (const auto& [name, header] : cpp::libraryFunctions()) {
      CompletionCandidate c;
      c.text = name;
      c.display = name;
      c.kind = QStringLiteral("function");
      c.detail = header;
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
    for (const CompletionCandidate& c : collectFromDocument(fullText)) pushUnique(candidates, c);
  } else {
    // 普通前缀：代码片段 / 关键字 / 类型 / 常量 / 库函数 / 文档标识符
    addSnippets();
    addTable(cpp::keywords(), QStringLiteral("keyword"));
    addTable(cpp::types(), QStringLiteral("type"));
    addTable(cpp::constants(), QStringLiteral("constant"));
    addLibrary();
    for (const CompletionCandidate& c : collectFromDocument(fullText)) pushUnique(candidates, c);
  }

  return filterAndSort(std::move(candidates), prefix, limit);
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

  // 模糊匹配兜底：精确前缀候选不足时，把"前缀为 display 子序列"的候选排在尾部
  // （neovim 风格；前缀 ≥3 字符才启用，detail 标注"模糊"）。
  if (prefix.size() >= kMinFuzzyPrefix && result.size() < limit) {
    const int exactCount = result.size();
    for (const CompletionCandidate& c : candidates) {
      if (result.size() >= limit) break;
      if (c.display.startsWith(prefix, Qt::CaseInsensitive)) continue;
      if (!isSubsequence(prefix, c.display)) continue;
      bool already = false;
      for (int i = 0; i < exactCount; ++i) {
        if (result.at(i).text == c.text) {
          already = true;
          break;
        }
      }
      if (already) continue;
      CompletionCandidate fuzzy = c;
      fuzzy.detail = fuzzy.detail.isEmpty() ? QStringLiteral("模糊")
                                            : fuzzy.detail + QStringLiteral(" · 模糊");
      result << fuzzy;
    }
  }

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
