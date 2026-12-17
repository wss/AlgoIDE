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

QString normalizedTypeName(QString type) {
  type.remove(QStringLiteral("std::"));
  type.remove(QLatin1Char(' '));
  const int templateStart = type.indexOf(QLatin1Char('<'));
  if (templateStart >= 0) type.truncate(templateStart);
  return type;
}

// 轻量声明推断，不试图成为完整 C++ 语义分析器。支持局部变量和函数参数中的
// vector<int> nums、const std::string& s、ListNode* root 等刷题常见形式。
QString inferVariableType(const QString& text, const QString& objectName) {
  if (objectName.isEmpty()) return {};
  const QRegularExpression declaration(
      QStringLiteral(R"(\b((?:std::)?[A-Za-z_]\w*(?:\s*<[^;{}()=]+>)?)\s*[*&\s]*)") +
      QRegularExpression::escape(objectName) + QStringLiteral(R"(\b\s*(?=[=;,)\]\{]))"));
  QString inferred;
  QRegularExpressionMatchIterator it = declaration.globalMatch(text);
  while (it.hasNext()) inferred = normalizedTypeName(it.next().captured(1));
  return inferred;
}

QStringList sequenceMembers() {
  return {QStringLiteral("assign"), QStringLiteral("at"), QStringLiteral("back"),
          QStringLiteral("begin"), QStringLiteral("cbegin"), QStringLiteral("cend"),
          QStringLiteral("clear"), QStringLiteral("crbegin"), QStringLiteral("crend"),
          QStringLiteral("emplace"), QStringLiteral("empty"), QStringLiteral("end"),
          QStringLiteral("erase"), QStringLiteral("front"), QStringLiteral("insert"),
          QStringLiteral("rbegin"), QStringLiteral("rend"), QStringLiteral("resize"),
          QStringLiteral("size"), QStringLiteral("swap")};
}

QStringList associativeMembers() {
  return {QStringLiteral("begin"), QStringLiteral("cbegin"), QStringLiteral("cend"),
          QStringLiteral("clear"), QStringLiteral("contains"), QStringLiteral("count"),
          QStringLiteral("emplace"), QStringLiteral("empty"), QStringLiteral("end"),
          QStringLiteral("equal_range"), QStringLiteral("erase"), QStringLiteral("extract"),
          QStringLiteral("find"), QStringLiteral("insert"), QStringLiteral("lower_bound"),
          QStringLiteral("merge"), QStringLiteral("size"), QStringLiteral("swap"),
          QStringLiteral("upper_bound")};
}

// 返回空列表表示未知类型，由调用方退回原有通用候选；已知类型不混入其他结构的成员。
QStringList membersForType(const QString& type) {
  if (type == QLatin1String("ListNode"))
    return {QStringLiteral("next"), QStringLiteral("val")};
  if (type == QLatin1String("TreeNode"))
    return {QStringLiteral("left"), QStringLiteral("right"), QStringLiteral("val")};
  if (type == QLatin1String("Node"))
    return {QStringLiteral("neighbors"), QStringLiteral("val")};
  if (type == QLatin1String("vector")) {
    return sequenceMembers() + QStringList{QStringLiteral("capacity"), QStringLiteral("data"),
                                           QStringLiteral("emplace_back"), QStringLiteral("pop_back"),
                                           QStringLiteral("push_back"), QStringLiteral("reserve"),
                                           QStringLiteral("shrink_to_fit")};
  }
  if (type == QLatin1String("deque")) {
    return sequenceMembers() + QStringList{QStringLiteral("pop_back"), QStringLiteral("pop_front"),
                                           QStringLiteral("push_back"), QStringLiteral("push_front")};
  }
  if (type == QLatin1String("list")) {
    return sequenceMembers() + QStringList{QStringLiteral("pop_back"), QStringLiteral("pop_front"),
                                           QStringLiteral("push_back"), QStringLiteral("push_front"),
                                           QStringLiteral("remove"), QStringLiteral("reverse"),
                                           QStringLiteral("sort"), QStringLiteral("unique")};
  }
  if (type == QLatin1String("forward_list")) {
    return {QStringLiteral("assign"), QStringLiteral("before_begin"), QStringLiteral("begin"),
            QStringLiteral("cbefore_begin"), QStringLiteral("cbegin"), QStringLiteral("cend"),
            QStringLiteral("clear"), QStringLiteral("emplace_after"), QStringLiteral("emplace_front"),
            QStringLiteral("empty"), QStringLiteral("end"), QStringLiteral("erase_after"),
            QStringLiteral("front"), QStringLiteral("insert_after"), QStringLiteral("merge"),
            QStringLiteral("pop_front"), QStringLiteral("push_front"), QStringLiteral("remove"),
            QStringLiteral("remove_if"), QStringLiteral("reverse"), QStringLiteral("sort"),
            QStringLiteral("splice_after"), QStringLiteral("swap"), QStringLiteral("unique")};
  }
  if (type == QLatin1String("string") || type == QLatin1String("wstring")) {
    return sequenceMembers() +
           QStringList{QStringLiteral("append"), QStringLiteral("c_str"), QStringLiteral("compare"),
                       QStringLiteral("data"), QStringLiteral("ends_with"), QStringLiteral("find"),
                       QStringLiteral("find_first_not_of"), QStringLiteral("find_first_of"),
                       QStringLiteral("find_last_not_of"), QStringLiteral("find_last_of"),
                       QStringLiteral("length"), QStringLiteral("pop_back"), QStringLiteral("push_back"),
                       QStringLiteral("replace"), QStringLiteral("rfind"), QStringLiteral("starts_with"),
                       QStringLiteral("substr")};
  }
  if (type == QLatin1String("array"))
    return {QStringLiteral("at"), QStringLiteral("back"), QStringLiteral("begin"),
            QStringLiteral("cbegin"), QStringLiteral("cend"), QStringLiteral("data"),
            QStringLiteral("empty"), QStringLiteral("end"), QStringLiteral("fill"),
            QStringLiteral("front"), QStringLiteral("rbegin"), QStringLiteral("rend"),
            QStringLiteral("size"), QStringLiteral("swap")};
  if (type == QLatin1String("map") || type == QLatin1String("multimap") ||
      type == QLatin1String("unordered_map")) {
    return associativeMembers() + QStringList{QStringLiteral("insert_or_assign"),
                                              QStringLiteral("try_emplace")};
  }
  if (type == QLatin1String("set") || type == QLatin1String("multiset") ||
      type == QLatin1String("unordered_set"))
    return associativeMembers();
  if (type == QLatin1String("stack") || type == QLatin1String("priority_queue"))
    return {QStringLiteral("emplace"), QStringLiteral("empty"), QStringLiteral("pop"),
            QStringLiteral("push"), QStringLiteral("size"), QStringLiteral("swap"),
            QStringLiteral("top")};
  if (type == QLatin1String("queue"))
    return {QStringLiteral("back"), QStringLiteral("emplace"), QStringLiteral("empty"),
            QStringLiteral("front"), QStringLiteral("pop"), QStringLiteral("push"),
            QStringLiteral("size"), QStringLiteral("swap")};
  if (type == QLatin1String("pair"))
    return {QStringLiteral("first"), QStringLiteral("second"), QStringLiteral("swap")};
  if (type == QLatin1String("optional"))
    return {QStringLiteral("emplace"), QStringLiteral("has_value"), QStringLiteral("reset"),
            QStringLiteral("swap"), QStringLiteral("value"), QStringLiteral("value_or")};
  if (type == QLatin1String("shared_ptr") || type == QLatin1String("unique_ptr"))
    return {QStringLiteral("get"), QStringLiteral("reset"), QStringLiteral("swap")};
  if (type == QLatin1String("stringstream") || type == QLatin1String("ostringstream") ||
      type == QLatin1String("istringstream"))
    return {QStringLiteral("str")};
  return {};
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
    --i;
  } else if (i >= 2 && text.at(i - 1) == QLatin1Char('>') && text.at(i - 2) == QLatin1Char('-')) {
    ctx.memberAccess = true;
    ctx.pointerAccess = true;
    i -= 2;
  }
  if (ctx.memberAccess) {
    while (i > 0 && text.at(i - 1).isSpace()) --i;
    const int objectEnd = i;
    while (i > 0 && isIdentifierChar(text.at(i - 1))) --i;
    ctx.objectName = text.mid(i, objectEnd - i);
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
  const auto addTable = [&](const QStringList& table, const QString& kind,
                            const QString& detail = QString()) {
    for (const QString& word : table) {
      CompletionCandidate c;
      c.text = word;
      c.display = word;
      c.kind = kind;
      c.detail = detail;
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
    const QString type = inferVariableType(fullText.left(qBound(0, cursorPos, fullText.size())),
                                           ctx.objectName);
    const QStringList typedMembers = membersForType(type);
    if (!type.isEmpty() && !typedMembers.isEmpty()) {
      addTable(typedMembers, QStringLiteral("member"), type + QStringLiteral(" 成员"));
    } else {
      // 类型未知（表达式、auto、第三方类型等）时保留通用容器/LeetCode/文档兜底。
      addTable(cpp::containerMembers(), QStringLiteral("member"));
      for (const QString& needle : {QStringLiteral("ListNode"), QStringLiteral("TreeNode"),
                                    QStringLiteral("Node")}) {
        if (fullText.contains(needle)) {
          addTable(cpp::lcMembers(), QStringLiteral("member"));
          break;
        }
      }
      for (const CompletionCandidate& c : collectFromDocument(fullText)) pushUnique(candidates, c);
    }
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
