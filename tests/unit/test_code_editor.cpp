#include <gtest/gtest.h>

#include <QApplication>
#include <QFile>
#include <QLabel>
#include <QSignalSpy>
#include <QTemporaryDir>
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
  editor_->findNext(QStringLiteral("hello"), false, false);
  EXPECT_EQ(editor_->textCursor().selectedText(), QStringLiteral("hello"));

  editor_->findNext(QStringLiteral("hello"), false, false);
  EXPECT_EQ(editor_->textCursor().selectedText(), QStringLiteral("hello"));
}

TEST_F(CodeEditorViewTest, WholeWordFindSkipsSubstring) {
  // "print" 内嵌 "int"：全词匹配应跳过，命中独立的 "int"（索引 6）
  editor_->setPlainText(QStringLiteral("print int print"));
  QTextCursor cursor(editor_->document());
  cursor.setPosition(0);
  editor_->setTextCursor(cursor);

  editor_->findNext(QStringLiteral("int"), false, true);
  EXPECT_EQ(editor_->textCursor().selectedText(), QStringLiteral("int"));
  EXPECT_EQ(editor_->textCursor().selectionStart(), 6);
}

TEST_F(CodeEditorViewTest, FindAddsAllMatchHighlights) {
  editor_->setPlainText(QStringLiteral("hello world hello"));
  editor_->findNext(QStringLiteral("hello"), false, false);

  int matchCount = 0;
  for (const QTextEdit::ExtraSelection& s : editor_->extraSelections())
    if (s.format.background().color() == alg::theme::completionSelectedBg()) ++matchCount;
  EXPECT_EQ(matchCount, 2);

  editor_->clearFindHighlight();
  matchCount = 0;
  for (const QTextEdit::ExtraSelection& s : editor_->extraSelections())
    if (s.format.background().color() == alg::theme::completionSelectedBg()) ++matchCount;
  EXPECT_EQ(matchCount, 0);
}

TEST_F(CodeEditorViewTest, ReplaceAllReplacesEveryMatch) {
  editor_->setPlainText(QStringLiteral("hello world hello"));
  editor_->replaceAll(QStringLiteral("hello"), QStringLiteral("hi"), false, false);
  EXPECT_EQ(editor_->toPlainText(), QStringLiteral("hi world hi"));
}

TEST_F(CodeEditorViewTest, CtrlEnterEmitsSubmitWithoutNewline) {
  editor_->setPlainText(QStringLiteral("int x;"));
  QTextCursor cursor(editor_->document());
  cursor.movePosition(QTextCursor::End);
  editor_->setTextCursor(cursor);
  editor_->setFocus();

  QSignalSpy spy(editor_, &CodeEditorView::submitRequested);
  QTest::keyClick(editor_, Qt::Key_Return, Qt::ControlModifier);
  EXPECT_EQ(spy.count(), 1);
  EXPECT_EQ(editor_->toPlainText(), QStringLiteral("int x;"));  // 未插入换行
}

TEST_F(CodeEditorViewTest, WorkspaceDirtyShowsDotInHeader) {
  auto* header = editor_->findChild<QLabel*>(QStringLiteral("editorHeader"));
  ASSERT_NE(header, nullptr);

  editor_->setWorkspaceDirty(false);
  EXPECT_FALSE(header->text().contains(QStringLiteral("●")));

  editor_->setWorkspaceDirty(true);
  EXPECT_TRUE(header->text().contains(QStringLiteral("●")));
}

TEST_F(CodeEditorViewTest, SaveIfModifiedOnlyWritesWhenDirty) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  const QString path = dir.filePath(QStringLiteral("solution.cpp"));
  {
    QFile f(path);
    ASSERT_TRUE(f.open(QIODevice::WriteOnly));
    f.write("");
    f.close();
  }
  editor_->loadWorkspace(path);
  EXPECT_TRUE(editor_->saveIfModified());  // 干净 → 不写盘，返回已保存

  editor_->setFocus();
  QTest::keyClicks(editor_, QStringLiteral("int x;"));  // 触发用户修改
  EXPECT_TRUE(editor_->saveIfModified());

  QFile verify(path);
  ASSERT_TRUE(verify.open(QIODevice::ReadOnly));
  EXPECT_EQ(QString::fromUtf8(verify.readAll()), QStringLiteral("int x;"));
}

TEST_F(CodeEditorViewTest, SetEditableShowsPlaceholder) {
  editor_->setEditable(false);
  EXPECT_TRUE(editor_->isReadOnly());
  EXPECT_EQ(editor_->placeholderText(), QStringLiteral("从左侧选择题目开始编码"));

  editor_->setEditable(true);
  EXPECT_FALSE(editor_->isReadOnly());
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

TEST_F(CodeEditorViewTest, ScopedCompletionOpensWithoutTwoCharacterPrefix) {
  if (pluginDir().isEmpty()) GTEST_SKIP() << "ALGOIDE_PLUGIN_DIR not defined";
  alg::editor::PluginManager manager;
  manager.addSearchPath(pluginDir());
  manager.loadAll();
  editor_->setPluginManager(&manager);

  const QStringList inputs = {QStringLiteral("vector<int> nums; nums."),
                              QStringLiteral("ListNode* root; root->"),
                              QStringLiteral("std::")};
  for (const QString& input : inputs) {
    editor_->setPlainText(QString());
    editor_->setFocus();
    QTest::keyClicks(editor_, input);
    EXPECT_TRUE(editor_->completionVisible()) << input.toStdString();
    EXPECT_TRUE(editor_->completionPrefix().isEmpty()) << input.toStdString();
    QTest::keyClick(editor_, Qt::Key_Escape);
  }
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

TEST_F(CodeEditorViewTest, DeletionRefreshesCompletionEvenAfterPopupWasClosed) {
  if (pluginDir().isEmpty()) GTEST_SKIP() << "ALGOIDE_PLUGIN_DIR not defined";
  alg::editor::PluginManager manager;
  manager.addSearchPath(pluginDir());
  manager.loadAll();
  editor_->setPluginManager(&manager);

  editor_->setFocus();
  QTest::keyClicks(editor_, QStringLiteral("ret"));
  ASSERT_TRUE(editor_->completionVisible());
  QTest::keyClick(editor_, Qt::Key_Escape);
  ASSERT_FALSE(editor_->completionVisible());

  QTest::keyClick(editor_, Qt::Key_Backspace);
  EXPECT_EQ(editor_->toPlainText(), QStringLiteral("re"));
  EXPECT_TRUE(editor_->completionVisible());
  EXPECT_EQ(editor_->completionPrefix(), QStringLiteral("re"));

  QTest::keyClick(editor_, Qt::Key_Escape);
  editor_->setPlainText(QStringLiteral("rex"));
  QTextCursor cursor(editor_->document());
  cursor.setPosition(2);
  editor_->setTextCursor(cursor);
  QTest::keyClick(editor_, Qt::Key_Delete);
  EXPECT_EQ(editor_->toPlainText(), QStringLiteral("re"));
  EXPECT_TRUE(editor_->completionVisible());
  EXPECT_EQ(editor_->completionPrefix(), QStringLiteral("re"));
}

TEST_F(CodeEditorViewTest, RefreshThemeWithoutPluginsIsSafe) {
  editor_->refreshTheme();  // 无插件时不应崩溃
}

TEST_F(CodeEditorViewTest, SnippetAcceptMovesCursorToPlaceholder) {
  if (pluginDir().isEmpty()) GTEST_SKIP() << "ALGOIDE_PLUGIN_DIR not defined";
  alg::editor::PluginManager manager;
  manager.addSearchPath(pluginDir());
  manager.loadAll();
  editor_->setPluginManager(&manager);

  editor_->setFocus();
  QTest::keyClicks(editor_, QStringLiteral("fori"));
  ASSERT_TRUE(editor_->completionVisible());

  QTest::keyClick(editor_, Qt::Key_Return);  // 接受 fori 片段
  const QString expected = QStringLiteral("for (int i = 0; i < n; ++i) {\n    \n}");
  EXPECT_EQ(editor_->toPlainText(), expected);
  // 光标落在 $0 占位符位置（循环体内 4 空格缩进之后）
  EXPECT_EQ(editor_->textCursor().position(), expected.indexOf(QStringLiteral("\n    \n")) + 5);
  EXPECT_FALSE(editor_->completionVisible());
}

TEST_F(CodeEditorViewTest, NoCompletionInsideCommentOrString) {
  if (pluginDir().isEmpty()) GTEST_SKIP() << "ALGOIDE_PLUGIN_DIR not defined";
  alg::editor::PluginManager manager;
  manager.addSearchPath(pluginDir());
  manager.loadAll();
  editor_->setPluginManager(&manager);

  // 注释内输入不弹出补全
  editor_->setPlainText(QStringLiteral("// ret"));
  QTextCursor cursor(editor_->document());
  cursor.movePosition(QTextCursor::End);
  editor_->setTextCursor(cursor);
  editor_->setFocus();
  QTest::keyClicks(editor_, QStringLiteral("x"));
  EXPECT_FALSE(editor_->completionVisible());

  // 字符串内输入不弹出补全
  editor_->setPlainText(QStringLiteral("string s = \"ret"));
  QTextCursor cursor2(editor_->document());
  cursor2.movePosition(QTextCursor::End);
  editor_->setTextCursor(cursor2);
  QTest::keyClicks(editor_, QStringLiteral("x"));
  EXPECT_FALSE(editor_->completionVisible());
}
