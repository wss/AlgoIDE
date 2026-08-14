#include <gtest/gtest.h>

#include <QApplication>
#include <QTest>
#include <QTextCursor>

#include "plugins/plugin_manager.h"
#include "ui/code_editor_view.h"
#include "ui/theme_palette.h"

using alg::CodeEditorView;

namespace {

QString pluginDir() {
#ifdef ALGOIDE_PLUGIN_DIR
  return QStringLiteral(ALGOIDE_PLUGIN_DIR);
#else
  return {};
#endif
}

}  // namespace

class CodeEditorViewTest : public ::testing::Test {
 protected:
  void SetUp() override {
    editor_ = new CodeEditorView;
    editor_->show();
    QTest::qWait(10);
  }

  void TearDown() override { delete editor_; }

  CodeEditorView* editor_ = nullptr;
};

// ============================ 自动缩进纯逻辑 ============================

TEST(CodeEditorIndentLogic, KeepsIndentForPlainLine) {
  EXPECT_EQ(CodeEditorView::nextLineIndent(QStringLiteral("    int x = 1;"), 4), 4);
}

TEST(CodeEditorIndentLogic, AddsLevelAfterOpeningBrace) {
  EXPECT_EQ(CodeEditorView::nextLineIndent(QStringLiteral("    int main() {"), 4), 8);
}

TEST(CodeEditorIndentLogic, HandlesTabsAndEmptyLine) {
  EXPECT_EQ(CodeEditorView::nextLineIndent(QStringLiteral(""), 4), 0);
  EXPECT_EQ(CodeEditorView::nextLineIndent(QStringLiteral("\t\tint x;"), 4), 8);
}

// ============================ 编辑器行为 ============================

TEST_F(CodeEditorViewTest, EnterKeepsIndent) {
  editor_->setPlainText(QStringLiteral("    int x = 1;"));
  QTextCursor cursor(editor_->document());
  cursor.movePosition(QTextCursor::End);
  editor_->setTextCursor(cursor);
  editor_->setFocus();

  QTest::keyClick(editor_, Qt::Key_Return);

  EXPECT_EQ(editor_->toPlainText(), QStringLiteral("    int x = 1;\n    "));
}

TEST_F(CodeEditorViewTest, EnterIndentsAfterOpeningBrace) {
  editor_->setPlainText(QStringLiteral("int main() {"));
  QTextCursor cursor(editor_->document());
  cursor.movePosition(QTextCursor::End);
  editor_->setTextCursor(cursor);
  editor_->setFocus();

  QTest::keyClick(editor_, Qt::Key_Return);

  EXPECT_EQ(editor_->toPlainText(), QStringLiteral("int main() {\n    "));
}

TEST_F(CodeEditorViewTest, ClosingBraceOutdentsLine) {
  editor_->setPlainText(QStringLiteral("int main() {\n    "));
  QTextCursor cursor(editor_->document());
  cursor.movePosition(QTextCursor::End);
  editor_->setTextCursor(cursor);
  editor_->setFocus();

  QTest::keyClick(editor_, Qt::Key_BraceRight);

  EXPECT_EQ(editor_->toPlainText(), QStringLiteral("int main() {\n}"));
}

TEST_F(CodeEditorViewTest, TabIndentsSelectionAndBacktabReverts) {
  editor_->setPlainText(QStringLiteral("int a;\nint b;"));
  editor_->selectAll();
  editor_->setFocus();

  QTest::keyClick(editor_, Qt::Key_Tab);
  EXPECT_EQ(editor_->toPlainText(), QStringLiteral("    int a;\n    int b;"));

  editor_->selectAll();
  QTest::keyClick(editor_, Qt::Key_Backtab);
  EXPECT_EQ(editor_->toPlainText(), QStringLiteral("int a;\nint b;"));
}

TEST_F(CodeEditorViewTest, TabWithoutSelectionInsertsSpaces) {
  editor_->setPlainText(QStringLiteral("int a;"));
  editor_->setFocus();
  QTextCursor cursor(editor_->document());
  cursor.movePosition(QTextCursor::End);
  editor_->setTextCursor(cursor);

  QTest::keyClick(editor_, Qt::Key_Tab);
  EXPECT_EQ(editor_->toPlainText(), QStringLiteral("int a;    "));
}

TEST_F(CodeEditorViewTest, BracketMatchAddsExtraSelection) {
  editor_->setPlainText(QStringLiteral("int f() { return (1 + 2); }"));
  QTextCursor cursor(editor_->document());
  cursor.setPosition(9);  // '(' 之后
  editor_->setTextCursor(cursor);

  const QList<QTextEdit::ExtraSelection> selections = editor_->extraSelections();
  bool sawMatch = false;
  for (const QTextEdit::ExtraSelection& s : selections) {
    if (s.format.background().color() == alg::theme::syntaxBracketMatch()) sawMatch = true;
  }
  EXPECT_TRUE(sawMatch);
}

TEST_F(CodeEditorViewTest, UnmatchedBracketMarksError) {
  editor_->setPlainText(QStringLiteral("int x = (1 + 2;"));
  QTextCursor cursor(editor_->document());
  cursor.setPosition(9);  // '(' 之后
  editor_->setTextCursor(cursor);

  const QList<QTextEdit::ExtraSelection> selections = editor_->extraSelections();
  bool sawError = false;
  for (const QTextEdit::ExtraSelection& s : selections) {
    if (s.format.underlineColor() == alg::theme::syntaxBracketError()) sawError = true;
  }
  EXPECT_TRUE(sawError);
}

TEST_F(CodeEditorViewTest, FindNextSelectsMatch) {
  editor_->setPlainText(QStringLiteral("hello world hello"));
  editor_->findNext(QStringLiteral("hello"), false);
  EXPECT_EQ(editor_->textCursor().selectedText(), QStringLiteral("hello"));

  editor_->findNext(QStringLiteral("hello"), false);
  EXPECT_EQ(editor_->textCursor().selectedText(), QStringLiteral("hello"));
}

TEST_F(CodeEditorViewTest, ReplaceAllReplacesEveryMatch) {
  editor_->setPlainText(QStringLiteral("hello world hello"));
  editor_->replaceAll(QStringLiteral("hello"), QStringLiteral("hi"), false);
  EXPECT_EQ(editor_->toPlainText(), QStringLiteral("hi world hi"));
}

TEST_F(CodeEditorViewTest, NoCompletionWithoutPlugins) {
  editor_->setPlainText(QStringLiteral("ret"));
  editor_->setFocus();
  QTest::keyClicks(editor_, QStringLiteral("ret"));
  EXPECT_FALSE(editor_->completionVisible());
}

TEST_F(CodeEditorViewTest, CompletionPopupAcceptsWithEnter) {
  if (pluginDir().isEmpty()) GTEST_SKIP() << "ALGOIDE_PLUGIN_DIR not defined";
  alg::editor::PluginManager manager;
  manager.addSearchPath(pluginDir());
  manager.loadAll();
  editor_->setPluginManager(&manager);

  editor_->setFocus();
  QTest::keyClicks(editor_, QStringLiteral("ret"));

  ASSERT_TRUE(editor_->completionVisible());
  EXPECT_EQ(editor_->completionPrefix(), QStringLiteral("ret"));

  QTest::keyClick(editor_, Qt::Key_Return);  // 接受首个候选 "return"
  EXPECT_EQ(editor_->toPlainText(), QStringLiteral("return"));
  EXPECT_FALSE(editor_->completionVisible());
}

TEST_F(CodeEditorViewTest, CompletionDismissesOnEscape) {
  if (pluginDir().isEmpty()) GTEST_SKIP() << "ALGOIDE_PLUGIN_DIR not defined";
  alg::editor::PluginManager manager;
  manager.addSearchPath(pluginDir());
  manager.loadAll();
  editor_->setPluginManager(&manager);

  editor_->setFocus();
  QTest::keyClicks(editor_, QStringLiteral("ret"));
  ASSERT_TRUE(editor_->completionVisible());

  QTest::keyClick(editor_, Qt::Key_Escape);
  EXPECT_FALSE(editor_->completionVisible());
  EXPECT_EQ(editor_->toPlainText(), QStringLiteral("ret"));
}

TEST_F(CodeEditorViewTest, RefreshThemeWithoutPluginsIsSafe) {
  editor_->refreshTheme();  // 无插件时不应崩溃
}
