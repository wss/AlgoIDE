#pragma once

#include <QPlainTextEdit>
#include <QSet>
#include <QTimer>

#include "core/compile_error.h"
#include "plugins/editor_plugin_api.h"

class QFocusEvent;
class QLabel;
class QSyntaxHighlighter;

namespace alg {

class CompletionPopup;
class FindBar;
class LineNumberArea;

namespace editor {
class PluginManager;
}

// 代码编辑器（TDD 7.1 / 6.13）：QPlainTextEdit 核心 + 插件化能力。
//  - 编辑器核心：行号区、当前行/错误行/括号匹配高亮、自动缩进、Tab 缩进块、查找替换；
//  - 插件能力（经 PluginManager 注入）：语法高亮（ISyntaxHighlightProvider）、
//    自动补全（ICompletionProvider，neovim 风格弹出菜单）；
//  - 插件缺失时退化为纯文本编辑，不影响编译/运行/提交主链路。
class CodeEditorView : public QPlainTextEdit {
  Q_OBJECT

  friend class LineNumberArea;  // 行号区访问 firstVisibleBlock/blockBoundingGeometry 等 protected 成员

  public:
  explicit CodeEditorView(QWidget* parent = nullptr);
  ~CodeEditorView() override;

  void loadWorkspace(const QString& solutionPath);
  void save();
  // 仅当文档有未保存改动时才写盘；返回是否已处于“已保存”状态（M2 草稿保护）。
  bool saveIfModified();
  QString currentFilePath() const { return filePath_; }
  void locateError(const CompileErrorItem& item);

  // 插件接入（Application 装配后调用一次；可重复调用以刷新提供者）
  void setPluginManager(alg::editor::PluginManager* manager);
  // 查找/替换条（MainWindow 装配注入，嵌入编辑器面板布局）
  void setFindBar(FindBar* findBar);
  // 主题切换后刷新：重建高亮器、行号区、补全弹窗配色、顶部文件名条
  void refreshTheme();
  // 编辑器等宽字号与正文色（hex 空串 = 跟随主题 token）
  void applyAppearance(int pointSize, const QString& fgHex);

  // 只读态（未选题时不可编辑，显示占位提示「从左侧选择题目开始编码」）。
  // 不用 setReadOnly 名，避免与 QPlainTextEdit 混淆。
  void setEditable(bool editable);
  // 未保存圆点（瑞士规格）：控制顶部文件名条脏标记「●」。
  void setWorkspaceDirty(bool dirty);

  // 行号区需要（LineNumberArea 使用）
  int lineNumberAreaWidth() const;
  int lineNumberAtY(int y) const;
  bool hasBreakpoint(int line1Based) const { return breakpoints_.contains(line1Based); }
  QSet<int> breakpoints() const { return breakpoints_; }
  void toggleBreakpoint(int line1Based);
  void setDebugLine(int line1Based);
  void clearDebugLine();

  // 自动缩进纯逻辑（单测）：上一行文本 → 新行缩进空格数
  static int nextLineIndent(const QString& prevLineText, int indentWidth);

  int indentWidth() const { return indentWidth_; }
  void setIndentWidth(int width) { indentWidth_ = width; }

  // 补全交互（测试 / 无障碍接口）
  bool completionVisible() const;
  QString completionPrefix() const;

  signals:
  void textEdited();
  // 工作区载入/路径变化（MainWindow 用于标题栏文件名）
  void filePathChanged(const QString& filePath);
  // Ctrl+Enter → 提交（PRD 20.2 / TDD 7.3；不插入换行）
  void submitRequested();
  void breakpointsChanged();

  public slots:
  void findNext(const QString& text, bool caseSensitive, bool wholeWord);
  void findPrev(const QString& text, bool caseSensitive, bool wholeWord);
  void replaceCurrent(const QString& text, const QString& replacement, bool caseSensitive,
                      bool wholeWord);
  void replaceAll(const QString& text, const QString& replacement, bool caseSensitive,
                  bool wholeWord);
  // 查找条关闭：清除匹配高亮
  void clearFindHighlight();

  protected:
  void keyPressEvent(QKeyEvent* event) override;
  void resizeEvent(QResizeEvent* event) override;
  void focusOutEvent(QFocusEvent* event) override;

  private:
  // ---- 顶部文件名条 ----
  void applyHeaderStyle();
  void updateHeaderLabel();

  // ---- 行号区 ----
  void updateLineNumberAreaWidth();
  void updateLineNumberArea(const QRect& rect, int dy);

  // ---- 装饰（ExtraSelection 合并渲染） ----
  void updateExtraSelections();
  void highlightErrorLine(int line);
  void matchBrackets();

  // ---- 补全 ----
  void triggerCompletion(bool manual);
  void refreshCompletion();
  void acceptCompletion();
  void dismissCompletion();
  void positionCompletionPopup();
  QVector<alg::editor::CompletionCandidate> collectCandidates() const;

  // ---- 编辑行为 ----
  void handleEnterKey();
  void handleClosingBraceKey();
  void handleTabKey(bool shift);
  void indentSelection(bool add);

  // ---- 查找 ----
  int countMatches(const QString& text, bool caseSensitive, bool wholeWord) const;
  int matchIndexBefore(const QString& text, bool caseSensitive, bool wholeWord,
                       int position) const;
  void updateFindHighlights(const QString& text, bool caseSensitive, bool wholeWord);

  void rebuildHighlighters();
  void applyEditorFontAndColor();

  QString filePath_;
  bool loading_ = false;
  int indentWidth_ = 4;
  bool workspaceDirty_ = false;

  QLabel* headerLabel_ = nullptr;
  LineNumberArea* lineNumberArea_ = nullptr;
  QVector<QSyntaxHighlighter*> highlighters_;
  CompletionPopup* popup_ = nullptr;
  FindBar* findBar_ = nullptr;
  alg::editor::PluginManager* pluginManager_ = nullptr;
  QVector<alg::editor::ICompletionProvider*> completionProviders_;
  QString completionPrefix_;
  bool completionManual_ = false;
  bool completionKeyHandling_ = false;

  int errorLine_ = -1;   // 0-based
  int debugLine_ = -1;   // 0-based，-1 无
  QSet<int> breakpoints_;  // 1-based
  QTimer errorLineTimer_;
  int bracketMatchPos_ = -1;  // 配对括号位置（characterAt 索引）
  int bracketErrorPos_ = -1;  // 未配对括号位置

  int editorPointSize_ = 12;
  QString editorFgHex_;

  // 查找高亮（所有匹配项加入 ExtraSelection）
  QString findText_;
  bool findCaseSensitive_ = false;
  bool findWholeWord_ = false;
};

}  // namespace alg
