#include "core/debug_value_format.h"

#include <QRegularExpression>

namespace alg {

bool isOpaqueDebugValue(const QString& value) {
  const QString v = value.trimmed();
  if (v.isEmpty() || v == QLatin1String("{...}")) return true;
  if (v.contains(QLatin1String("_M_"))) return true;
  if (v.contains(QLatin1String("allocator"))) return true;
  if (v.contains(QLatin1String("No data fields"))) return true;
  if (v.contains(QLatin1String("<std::"))) return true;
  if (v.contains(QLatin1String("std::_"))) return true;
  return false;
}

bool isSimpleDebugValue(const QString& value) {
  const QString v = value.trimmed();
  if (v.isEmpty()) return false;
  if (isOpaqueDebugValue(v)) return false;
  static const QRegularExpression re(
      QStringLiteral(R"(^-?\d+(\.\d+)?(e[+-]?\d+)?$|^0x[0-9a-fA-F]+$|^true$|^false$|^nullptr$|^NULL$)"));
  if (re.match(v).hasMatch()) return true;
  if (v.startsWith(QLatin1Char('"')) && v.endsWith(QLatin1Char('"')) && v.size() <= 200) return true;
  if (v.startsWith(QLatin1Char('<')) && v.endsWith(QLatin1Char('>'))) return true;
  if (v.startsWith(QLatin1Char('{')) && v.endsWith(QLatin1Char('}')) && !v.contains(QLatin1Char('<')))
    return v.size() <= 240;
  return false;
}

int parseMiInt(const QString& value, bool* ok) {
  QString v = value.trimmed();
  const int space = v.indexOf(QLatin1Char(' '));
  if (space > 0) v = v.left(space);
  v.remove(QLatin1Char('"'));
  while (!v.isEmpty() && !v.back().isDigit() && v.back() != QLatin1Char('-')) v.chop(1);
  bool localOk = false;
  const int n = v.toInt(&localOk, 0);
  if (ok) *ok = localOk;
  return localOk ? n : 0;
}

QString stripMiQuotes(const QString& value) {
  QString v = value.trimmed();
  if (v.size() >= 2 && v.front() == QLatin1Char('"') && v.back() == QLatin1Char('"'))
    return v.mid(1, v.size() - 2);
  return v;
}

QString compactDebugElem(const QString& value) {
  const QString peeled = peelRefAddress(value).trimmed();
  if (isOpaqueDebugValue(peeled)) return QStringLiteral("…");
  if (isRefAddressValue(peeled)) return QStringLiteral("…");
  QString s = stripMiQuotes(peeled);
  const int spaceQuote = s.indexOf(QStringLiteral(" '"));
  if (spaceQuote > 0 && s.back() == QLatin1Char('\'')) s = s.left(spaceQuote);
  if (s.size() > 48) return s.left(45) + QStringLiteral("…");
  return s;
}

QString formatAlgoSequence(const QStringList& elems, int total, int shown) {
  QString out = QStringLiteral("[");
  out += elems.join(QStringLiteral(", "));
  if (shown < total) out += QStringLiteral(", … +%1").arg(total - shown);
  out += QStringLiteral("]");
  return out;
}

QString formatListNodeChain(const QStringList& vals, bool truncated, bool endedNull) {
  if (vals.isEmpty()) return endedNull ? QStringLiteral("null") : QStringLiteral("?");
  QString out = vals.join(QStringLiteral(" → "));
  if (truncated) out += QStringLiteral(" → …");
  else if (endedNull) out += QStringLiteral(" → null");
  return out;
}

bool isNullPtrValue(const QString& value) {
  const QString v = value.trimmed();
  return v == QLatin1String("0x0") || v.startsWith(QLatin1String("0x0 ")) ||
         v == QLatin1String("NULL") || v == QLatin1String("nullptr") ||
         v == QLatin1String("(void *) 0x0");
}

bool isRefAddressValue(const QString& value) {
  const QString v = peelRefAddress(value).trimmed();
  static const QRegularExpression re(QStringLiteral(R"(^@?0x[0-9a-fA-F]+$)"));
  if (re.match(v).hasMatch() && (value.contains(QLatin1Char('@')) || v.startsWith(QLatin1String("0x")))) {
    // 纯地址：引用被打成 @0x…；0x0 当空指针另算
    return v != QLatin1String("0x0") && !v.startsWith(QLatin1String("0x0"));
  }
  return value.contains(QLatin1String("@0x")) && !value.contains(QLatin1Char(':'));
}

QString peelRefAddress(const QString& value) {
  const QString v = value.trimmed();
  const int at = v.lastIndexOf(QLatin1Char('@'));
  if (at < 0) return v;
  const int colon = v.indexOf(QLatin1Char(':'), at);
  if (colon > at) {
    const QString rest = v.mid(colon + 1).trimmed();
    if (!rest.isEmpty()) return rest;
  }
  return v.mid(at);
}

bool looksLikePairValue(const QString& value) {
  return value.contains(QLatin1String("first")) && value.contains(QLatin1String("second"));
}

QString formatAssocPair(const QString& value) {
  const QString v = peelRefAddress(value);
  static const QRegularExpression re(
      QStringLiteral(R"(first\s*=\s*(.+?)\s*,\s*second\s*=\s*(.+?)(?:\}|$))"));
  const auto m = re.match(v);
  if (m.hasMatch())
    return compactDebugElem(m.captured(1)) + QStringLiteral(": ") + compactDebugElem(m.captured(2));
  return compactDebugElem(v);
}

QString formatAssocMap(const QStringList& entries, int total, int shown) {
  QString out = QStringLiteral("{");
  out += entries.join(QStringLiteral(", "));
  if (shown < total) out += QStringLiteral(", … +%1").arg(total - shown);
  out += QStringLiteral("}");
  return out;
}

QString extractHexAddr(const QString& value) {
  static const QRegularExpression re(QStringLiteral(R"(0x[0-9a-fA-F]+)"));
  const auto m = re.match(value);
  return m.hasMatch() ? m.captured(0) : QString();
}

QString formatStdPrinterMap(const QString& value) {
  const QString v = value.trimmed();
  if (!v.contains(QLatin1String("unordered_map")) && !v.contains(QLatin1String("std::map")))
    return {};
  if (!v.contains(QLatin1String(" with ")) || !v.contains(QLatin1String("element"))) return {};
  if (v.contains(QLatin1String("with 0 element"))) return QStringLiteral("{}");
  static const QRegularExpression re(QStringLiteral(R"(\[([^\]]+)\]\s*=\s*([^,}\n]+))"));
  QStringList entries;
  auto it = re.globalMatch(v);
  while (it.hasNext()) {
    const auto m = it.next();
    entries.push_back(compactDebugElem(m.captured(1).trimmed()) + QStringLiteral(": ") +
                      compactDebugElem(m.captured(2).trimmed()));
    if (entries.size() >= 24) break;
  }
  if (entries.isEmpty()) return {};
  return formatAssocMap(entries, entries.size(), entries.size());
}

}  // namespace alg
