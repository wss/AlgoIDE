#include "plugins/builtin/cpp_highlighter.h"

#include <QRegularExpression>
#include <QTextDocument>

#include "plugins/builtin/cpp_tokens.h"
#include "ui/theme_palette.h"

namespace alg::editor {

namespace {

const QRegularExpression& identifierRe() {
  static const QRegularExpression re(QStringLiteral(R"([A-Za-z_][A-Za-z0-9_]*)"));
  return re;
}

const QRegularExpression& numberRe() {
  // 十六进制 / 二进制 / 十进制（含小数、指数、字面量后缀、C++14 数字分隔符）
  static const QRegularExpression re(QStringLiteral(
      R"(\b(?:0[xX][0-9a-fA-F']+|0[bB][01']+|\d[\d']*(?:\.[\d']*)?(?:[eE][+-]?\d+)?[fFuUlL]*)\b)"));
  return re;
}

QTextCharFormat fmt(const QColor& color) {
  QTextCharFormat f;
  f.setForeground(color);
  return f;
}

bool isPascalCaseType(const QString& word) {
  if (word.isEmpty() || !word.front().isUpper()) return false;
  for (const QChar ch : word)
    if (ch.isLower()) return true;  // 全大写标识符通常是宏，不按类型着色
  return false;
}

bool validRawDelimiterChar(QChar ch) {
  return !ch.isSpace() && ch != QLatin1Char('(') && ch != QLatin1Char(')') &&
         ch != QLatin1Char('\\') && ch != QLatin1Char('"') && ch.unicode() < 128;
}

}  // namespace

CppHighlighter::CppHighlighter(QTextDocument* document) : QSyntaxHighlighter(document) {
  colors_ = loadColors();
}

void CppHighlighter::reloadColors() {
  colors_ = loadColors();
}

CppHighlighter::Colors CppHighlighter::loadColors() const {
  Colors c;
  c.keyword = theme::syntaxKeyword();
  c.type = theme::syntaxType();
  c.function = theme::syntaxFunction();
  c.string = theme::syntaxString();
  c.number = theme::syntaxNumber();
  c.comment = theme::syntaxComment();
  c.preprocessor = theme::syntaxPreprocessor();
  c.constant = theme::syntaxConstant();
  return c;
}

void CppHighlighter::highlightBlock(const QString& text) {
  int start = 0;
  setCurrentBlockState(0);
  // 状态 1 = 未闭合块注释；状态 2 = 默认 R"(...)"，不共用定界符状态。
  if (previousBlockState() == 1) {
    const int end = text.indexOf(QStringLiteral("*/"));
    if (end < 0) {
      setFormat(0, text.size(), fmt(colors_.comment));
      setCurrentBlockState(1);
      return;
    }
    setFormat(0, end + 2, fmt(colors_.comment));
    start = end + 2;
  } else if (previousBlockState() == 2) {
    const int end = text.indexOf(QStringLiteral(")\""));
    if (end < 0) {
      setFormat(0, text.size(), fmt(colors_.string));
      setCurrentBlockState(2);
      return;
    }
    setFormat(0, end + 2, fmt(colors_.string));
    start = end + 2;
  }

  // 预处理器行整体着色（<...> 与 "..." 内部按字符串色）。
  static const QRegularExpression preprocessorRe(QStringLiteral(R"(^\s*#)"));
  if (start == 0 && preprocessorRe.match(text).hasMatch()) {
    highlightPreprocessorLine(text);
    return;
  }

  highlightNormalLine(text, start);
}

void CppHighlighter::highlightPreprocessorLine(const QString& text) {
  setFormat(0, text.size(), fmt(colors_.preprocessor));
  // include 目标（<...> / "..."）单独按字符串色
  static const QRegularExpression includeRe(
      QStringLiteral(R"(<[^>\n]*>|"(?:\\.|[^"\\])*")"));
  QRegularExpressionMatchIterator it = includeRe.globalMatch(text);
  while (it.hasNext()) {
    const QRegularExpressionMatch m = it.next();
    setFormat(m.capturedStart(), m.capturedLength(), fmt(colors_.string));
  }
}

void CppHighlighter::highlightNormalLine(const QString& text, int start) {
  const int len = text.size();
  int i = start;
  while (i < len) {
    const QChar ch = text.at(i);

    // 单行注释
    if (ch == QLatin1Char('/') && i + 1 < len && text.at(i + 1) == QLatin1Char('/')) {
      setFormat(i, len - i, fmt(colors_.comment));
      return;
    }
    // 块注释
    if (ch == QLatin1Char('/') && i + 1 < len && text.at(i + 1) == QLatin1Char('*')) {
      const int end = text.indexOf(QStringLiteral("*/"), i + 2);
      if (end < 0) {
        setFormat(i, len - i, fmt(colors_.comment));
        setCurrentBlockState(1);
        return;
      }
      setFormat(i, end + 2 - i, fmt(colors_.comment));
      i = end + 2;
      continue;
    }
    // Raw String：R"(...)" 可跨行；自定义 delimiter 在本行内闭合时完整着色。
    if (ch == QLatin1Char('R') && i + 1 < len && text.at(i + 1) == QLatin1Char('"')) {
      int openParen = i + 2;
      while (openParen < len && openParen - (i + 2) <= 16 &&
             text.at(openParen) != QLatin1Char('(') &&
             validRawDelimiterChar(text.at(openParen)))
        ++openParen;
      if (openParen < len && text.at(openParen) == QLatin1Char('(') &&
          openParen - (i + 2) <= 16) {
        const QString delimiter = text.mid(i + 2, openParen - (i + 2));
        const QString terminator = QLatin1Char(')') + delimiter + QLatin1Char('"');
        const int end = text.indexOf(terminator, openParen + 1);
        if (end < 0) {
          setFormat(i, len - i, fmt(colors_.string));
          if (delimiter.isEmpty()) setCurrentBlockState(2);
          return;
        }
        const int literalEnd = end + terminator.size();
        setFormat(i, literalEnd - i, fmt(colors_.string));
        i = literalEnd;
        continue;
      }
    }
    // 字符串 / 字符字面量（含转义）
    if (ch == QLatin1Char('"') || ch == QLatin1Char('\'')) {
      int j = i + 1;
      while (j < len) {
        if (text.at(j) == QLatin1Char('\\')) {
          j += 2;
          continue;
        }
        if (text.at(j) == ch) {
          ++j;
          break;
        }
        ++j;
      }
      setFormat(i, j - i, fmt(colors_.string));
      i = j;
      continue;
    }
    // 数字
    if (ch.isDigit()) {
      const QRegularExpressionMatch m = numberRe().match(text, i);
      if (m.hasMatch() && m.capturedStart() == i) {
        setFormat(i, m.capturedLength(), fmt(colors_.number));
        i += m.capturedLength();
        continue;
      }
    }
    // 标识符 / 关键字 / 类型 / 常量 / 函数
    if (ch.isLetter() || ch == QLatin1Char('_')) {
      const QRegularExpressionMatch m = identifierRe().match(text, i);
      if (m.hasMatch() && m.capturedStart() == i) {
        const QString word = m.captured();
        QColor color;
        if (cpp::keywords().contains(word))
          color = colors_.keyword;
        else if (cpp::types().contains(word))
          color = colors_.type;
        else if (cpp::constants().contains(word))
          color = colors_.constant;
        else if (isPascalCaseType(word))
          color = colors_.type;
        if (color.isValid()) {
          setFormat(i, word.size(), fmt(color));
          i += word.size();
          continue;
        }
        // 函数名：标识符后（可含空白）紧跟 '('
        int j = i + word.size();
        while (j < len && text.at(j).isSpace()) ++j;
        if (j < len && text.at(j) == QLatin1Char('(')) {
          setFormat(i, word.size(), fmt(colors_.function));
          i += word.size();
          continue;
        }
        i += word.size();
        continue;
      }
    }
    ++i;
  }
}

}  // namespace alg::editor
