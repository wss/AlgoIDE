#include <gtest/gtest.h>

#include <QColor>
#include <QTextDocument>
#include <QTextLayout>

#include "plugins/builtin/cpp_highlighter.h"
#include "ui/theme_palette.h"

using alg::editor::CppHighlighter;

namespace {

// 断言 block 内 [start, start+length) 区间存在指定前景色的 format
bool hasFormatWithColor(const QTextBlock& block, int start, int length, const QColor& color) {
  const QVector<QTextLayout::FormatRange> ranges = block.layout()->formats();
  for (const QTextLayout::FormatRange& range : ranges) {
    if (range.start <= start && range.start + range.length >= start + length &&
        range.format.foreground().color() == color)
      return true;
  }
  return false;
}

}  // namespace

class CppHighlighterTest : public ::testing::Test {
 protected:
  void SetUp() override {
    document_ = new QTextDocument;
    highlighter_ = new CppHighlighter(document_);
  }

  void TearDown() override {
    delete highlighter_;
    delete document_;
  }

  void setCode(const QString& code) {
    document_->setPlainText(code);
    // QSyntaxHighlighter 在 Qt 6 经 QTimer(0) 延迟重刷；单测无事件循环时显式同步重刷
    highlighter_->rehighlight();
  }

  QTextDocument* document_ = nullptr;
  CppHighlighter* highlighter_ = nullptr;
};

TEST_F(CppHighlighterTest, HighlightsKeyword) {
  setCode(QStringLiteral("int main() { return 0; }"));
  QTextBlock block = document_->firstBlock();
  EXPECT_TRUE(hasFormatWithColor(block, block.text().indexOf(QStringLiteral("return")), 6,
                                 alg::theme::syntaxKeyword()));
}

TEST_F(CppHighlighterTest, HighlightsType) {
  setCode(QStringLiteral("vector<int> nums;"));
  QTextBlock block = document_->firstBlock();
  EXPECT_TRUE(hasFormatWithColor(block, 0, 6, alg::theme::syntaxType()));
  EXPECT_TRUE(hasFormatWithColor(block, block.text().indexOf(QStringLiteral("int")), 3,
                                 alg::theme::syntaxType()));
}

TEST_F(CppHighlighterTest, HighlightsStringAndComment) {
  setCode(QStringLiteral("string s = \"hello\"; // 注释"));
  QTextBlock block = document_->firstBlock();
  const int strPos = block.text().indexOf(QStringLiteral("\"hello\""));
  EXPECT_TRUE(hasFormatWithColor(block, strPos, 7, alg::theme::syntaxString()));
  const int commentPos = block.text().indexOf(QStringLiteral("//"));
  EXPECT_TRUE(hasFormatWithColor(block, commentPos, block.text().size() - commentPos,
                                 alg::theme::syntaxComment()));
}

TEST_F(CppHighlighterTest, HighlightsNumberAndConstant) {
  setCode(QStringLiteral("int x = 42; bool ok = true;"));
  QTextBlock block = document_->firstBlock();
  EXPECT_TRUE(hasFormatWithColor(block, block.text().indexOf(QStringLiteral("42")), 2,
                                 alg::theme::syntaxNumber()));
  EXPECT_TRUE(hasFormatWithColor(block, block.text().indexOf(QStringLiteral("true")), 4,
                                 alg::theme::syntaxConstant()));
}

TEST_F(CppHighlighterTest, HighlightsFunctionName) {
  setCode(QStringLiteral("int twoSum(int a) { helper(); }"));
  QTextBlock block = document_->firstBlock();
  EXPECT_TRUE(hasFormatWithColor(block, 4, 6, alg::theme::syntaxFunction()));
  EXPECT_TRUE(hasFormatWithColor(block, block.text().indexOf(QStringLiteral("helper")), 6,
                                 alg::theme::syntaxFunction()));
}

TEST_F(CppHighlighterTest, HighlightsPreprocessor) {
  setCode(QStringLiteral("#include <vector>"));
  QTextBlock block = document_->firstBlock();
  // 整行预处理器色（"<vector>" 段会被字符串色覆盖拆分，故断言 #include 段）
  EXPECT_TRUE(hasFormatWithColor(block, 0, 8, alg::theme::syntaxPreprocessor()));
  EXPECT_TRUE(hasFormatWithColor(block, block.text().indexOf(QLatin1Char('<')), 8,
                                 alg::theme::syntaxString()));
}

TEST_F(CppHighlighterTest, HandlesMultiLineComment) {
  setCode(QStringLiteral("int a; /* 第一行\n第二行 */ int b;"));
  // 第一块：注释开启 → state = 1
  QTextBlock first = document_->firstBlock();
  EXPECT_EQ(first.userState(), 1);
  EXPECT_TRUE(hasFormatWithColor(first, first.text().indexOf(QStringLiteral("/*")),
                                 first.text().size() - first.text().indexOf(QStringLiteral("/*")),
                                 alg::theme::syntaxComment()));
  // 第二块：注释延续直至 */
  QTextBlock second = first.next();
  EXPECT_EQ(second.userState(), 0);
  const int closePos = second.text().indexOf(QStringLiteral("*/"));
  EXPECT_TRUE(hasFormatWithColor(second, 0, closePos + 2, alg::theme::syntaxComment()));
}

TEST_F(CppHighlighterTest, HighlightsPascalCaseCustomTypesButNotMacros) {
  setCode(QStringLiteral("Solution solution; MyStruct data; int MAX_VALUE = 1;"));
  const QTextBlock block = document_->firstBlock();
  EXPECT_TRUE(hasFormatWithColor(block, 0, 8, alg::theme::syntaxType()));
  EXPECT_TRUE(hasFormatWithColor(block, block.text().indexOf(QStringLiteral("MyStruct")), 8,
                                 alg::theme::syntaxType()));
  EXPECT_FALSE(hasFormatWithColor(block, block.text().indexOf(QStringLiteral("MAX_VALUE")), 9,
                                  alg::theme::syntaxType()));
}

TEST_F(CppHighlighterTest, HandlesDefaultRawStringAcrossLines) {
  setCode(QStringLiteral("auto text = R\"(first line\nreturn 42; // raw, not code\n)\"; int n = 7;"));
  QTextBlock first = document_->firstBlock();
  EXPECT_EQ(first.userState(), 2);
  EXPECT_TRUE(hasFormatWithColor(first, first.text().indexOf(QStringLiteral("R\"")),
                                 first.text().size() - first.text().indexOf(QStringLiteral("R\"")),
                                 alg::theme::syntaxString()));

  const QTextBlock second = first.next();
  EXPECT_EQ(second.userState(), 2);
  EXPECT_TRUE(hasFormatWithColor(second, 0, second.text().size(), alg::theme::syntaxString()));
  EXPECT_FALSE(hasFormatWithColor(second, 0, 6, alg::theme::syntaxKeyword()));

  const QTextBlock third = second.next();
  EXPECT_EQ(third.userState(), 0);
  EXPECT_TRUE(hasFormatWithColor(third, 0, 2, alg::theme::syntaxString()));
  EXPECT_TRUE(hasFormatWithColor(third, third.text().indexOf(QStringLiteral("int")), 3,
                                 alg::theme::syntaxType()));
  EXPECT_TRUE(hasFormatWithColor(third, third.text().indexOf(QLatin1Char('7')), 1,
                                 alg::theme::syntaxNumber()));
}

TEST_F(CppHighlighterTest, HandlesSingleLineCustomRawDelimiter) {
  setCode(QStringLiteral("auto text = R\"tag(raw )\" // text)tag\"; return 1;"));
  const QTextBlock block = document_->firstBlock();
  const int rawStart = block.text().indexOf(QStringLiteral("R\""));
  const int rawEnd = block.text().indexOf(QStringLiteral(")tag\"")) + 5;
  EXPECT_TRUE(hasFormatWithColor(block, rawStart, rawEnd - rawStart, alg::theme::syntaxString()));
  EXPECT_TRUE(hasFormatWithColor(block, block.text().indexOf(QStringLiteral("return")), 6,
                                 alg::theme::syntaxKeyword()));
  EXPECT_EQ(block.userState(), 0);
}

TEST_F(CppHighlighterTest, RawStringDelimitersDoNotStartCommentHighlighting) {
  setCode(QStringLiteral("auto text = R\"(// not a comment\n/* still raw */\n)\";"));
  EXPECT_EQ(document_->firstBlock().userState(), 2);
  const QTextBlock second = document_->firstBlock().next();
  EXPECT_EQ(second.userState(), 2);
  EXPECT_TRUE(hasFormatWithColor(second, 0, second.text().size(), alg::theme::syntaxString()));
}

TEST_F(CppHighlighterTest, ReloadColorsIsInvokableViaMetaObject) {
  // H4：reloadColors 必须注册进元对象系统，编辑器才能经 QMetaObject::invokeMethod 命中。
  const QMetaObject* mo = highlighter_->metaObject();
  EXPECT_GE(mo->indexOfMethod("reloadColors()"), 0);
}

TEST_F(CppHighlighterTest, ReloadColorsFollowsTheme) {
  setCode(QStringLiteral("return 1;"));
  alg::theme::setMode(alg::theme::Mode::Light);
  highlighter_->reloadColors();
  highlighter_->rehighlight();  // 新颜色需重刷才落到 QTextLayout 格式
  QTextBlock block = document_->firstBlock();
  EXPECT_TRUE(hasFormatWithColor(block, 0, 6, alg::theme::syntaxKeyword()));
  alg::theme::setMode(alg::theme::Mode::Dark);
  highlighter_->reloadColors();
  highlighter_->rehighlight();
  EXPECT_TRUE(hasFormatWithColor(block, 0, 6, alg::theme::syntaxKeyword()));
}
