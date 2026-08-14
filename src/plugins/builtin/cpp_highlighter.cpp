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
  // 跨行块注释状态：1 = 本行起始于未闭合的 /* ... 之内。
  if (previousBlockState() == 1) {
    const int end = text.indexOf(QStringLiteral("*/"));
    if (end < 0) {
      setFormat(0, text.size(), fmt(colors_.comment));
      setCurrentBlockState(1);
      return;
    }
    setFormat(0, end + 2, fmt(colors_.comment));
    setCurrentBlockState(0);
  }

  // 预处理器行整体着色（<...> 与 "..." 内部按字符串色）。
  static const QRegularExpression preprocessorRe(QStringLiteral(R"(^\s*#)"));
  if (preprocessorRe.match(text).hasMatch()) {
    highlightPreprocessorLine(text);
    return;
  }

  highlightNormalLine(text);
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

void CppHighlighter::highlightNormalLine(const QString& text) {
  const int len = text.size();
  int i = 0;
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
