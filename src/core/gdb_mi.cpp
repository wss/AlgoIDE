#include "core/gdb_mi.h"

#include <QRegularExpression>

namespace alg {

namespace {

int matchingBrace(const QString& s, int open) {
  int depth = 0;
  bool inStr = false;
  bool esc = false;
  for (int i = open; i < s.size(); ++i) {
    const QChar c = s.at(i);
    if (inStr) {
      if (esc) {
        esc = false;
        continue;
      }
      if (c == QLatin1Char('\\')) {
        esc = true;
        continue;
      }
      if (c == QLatin1Char('"')) inStr = false;
      continue;
    }
    if (c == QLatin1Char('"')) {
      inStr = true;
      continue;
    }
    if (c == QLatin1Char('{')) ++depth;
    else if (c == QLatin1Char('}')) {
      --depth;
      if (depth == 0) return i;
    }
  }
  return -1;
}

DebugFrame frameFromBody(const QString& body) {
  DebugFrame f;
  f.level = miField(body, QStringLiteral("level")).toInt();
  f.func = miField(body, QStringLiteral("func"));
  f.file = miField(body, QStringLiteral("file"));
  if (f.file.isEmpty()) f.file = miField(body, QStringLiteral("fullname"));
  const QString line = miField(body, QStringLiteral("line"));
  f.line = line.isEmpty() ? -1 : line.toInt();
  return f;
}

}  // namespace

QString miUnquote(const QString& quoted) {
  QString s = quoted.trimmed();
  if (s.size() >= 2 && s.front() == QLatin1Char('"') && s.back() == QLatin1Char('"'))
    s = s.mid(1, s.size() - 2);
  QString out;
  out.reserve(s.size());
  bool esc = false;
  for (const QChar c : s) {
    if (esc) {
      if (c == QLatin1Char('n')) out += QLatin1Char('\n');
      else if (c == QLatin1Char('t')) out += QLatin1Char('\t');
      else if (c == QLatin1Char('r')) out += QLatin1Char('\r');
      else out += c;
      esc = false;
      continue;
    }
    if (c == QLatin1Char('\\')) {
      esc = true;
      continue;
    }
    out += c;
  }
  return out;
}

QString miField(const QString& blob, const QString& key) {
  const QRegularExpression re(
      QStringLiteral(R"re((?:^|[,{])%1="((?:\\.|[^"\\])*)")re").arg(QRegularExpression::escape(key)));
  const auto m = re.match(blob);
  if (!m.hasMatch()) return QString();
  return miUnquote(QStringLiteral("\"") + m.captured(1) + QLatin1Char('"'));
}

QString parseMiStream(const QString& line) {
  const QString t = line.trimmed();
  if (t.size() < 2) return QString();
  const QChar prefix = t.front();
  if (prefix != QLatin1Char('~') && prefix != QLatin1Char('@') && prefix != QLatin1Char('&'))
    return QString();
  return miUnquote(t.mid(1));
}

QVector<DebugFrame> parseMiStack(const QString& payload) {
  QVector<DebugFrame> frames;
  int i = 0;
  while (i < payload.size()) {
    const int pos = payload.indexOf(QLatin1String("frame="), i);
    if (pos < 0) break;
    const int brace = payload.indexOf(QLatin1Char('{'), pos);
    if (brace < 0) break;
    const int end = matchingBrace(payload, brace);
    if (end < 0) break;
    frames.push_back(frameFromBody(payload.mid(brace + 1, end - brace - 1)));
    i = end + 1;
  }
  return frames;
}

QVector<DebugVar> parseMiVariables(const QString& payload) {
  QVector<DebugVar> vars;
  int i = 0;
  while (i < payload.size()) {
    const int brace = payload.indexOf(QLatin1Char('{'), i);
    if (brace < 0) break;
    const int end = matchingBrace(payload, brace);
    if (end < 0) break;
    const QString body = payload.mid(brace + 1, end - brace - 1);
    DebugVar v;
    v.name = miField(body, QStringLiteral("name"));
    v.value = miField(body, QStringLiteral("value"));
    if (v.value.isEmpty()) v.value = miField(body, QStringLiteral("type"));
    if (!v.name.isEmpty()) vars.push_back(std::move(v));
    i = end + 1;
  }
  return vars;
}

bool parseMiStopped(const QString& line, MiStopped* out) {
  if (!out) return false;
  const int star = line.indexOf(QLatin1Char('*'));
  if (star < 0) return false;
  const QString rest = line.mid(star);
  if (!rest.startsWith(QStringLiteral("*stopped"))) return false;
  out->reason = miField(rest, QStringLiteral("reason"));
  out->func = miField(rest, QStringLiteral("func"));
  out->file = miField(rest, QStringLiteral("file"));
  if (out->file.isEmpty()) out->file = miField(rest, QStringLiteral("fullname"));
  const QString lineNo = miField(rest, QStringLiteral("line"));
  out->line = lineNo.isEmpty() ? -1 : lineNo.toInt();
  return true;
}

bool isMiPrompt(const QString& line) {
  return line.trimmed() == QLatin1String("(gdb)");
}

bool parseMiResultClass(const QString& line, QString* cls, QString* payload) {
  const int caret = line.indexOf(QLatin1Char('^'));
  if (caret < 0) return false;
  const QString rest = line.mid(caret + 1);
  const int comma = rest.indexOf(QLatin1Char(','));
  if (comma < 0) {
    if (cls) *cls = rest.trimmed();
    if (payload) payload->clear();
    return !cls || !cls->isEmpty();
  }
  if (cls) *cls = rest.left(comma);
  if (payload) *payload = rest.mid(comma + 1);
  return true;
}

}  // namespace alg
