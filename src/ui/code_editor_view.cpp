#include "ui/code_editor_view.h"

#include <QFile>
#include <QFileInfo>
#include <QFocusEvent>
#include <QFont>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLabel>
#include <QScreen>
#include <QScrollBar>
#include <QScopedValueRollback>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

#include "infra/log_service.h"
#include "plugins/builtin/cpp_completion_engine.h"
#include "plugins/plugin_manager.h"
#include "ui/completion_popup.h"
#include "ui/find_bar.h"
#include "ui/line_number_area.h"
#include "ui/theme_palette.h"

namespace alg {

namespace {
const QString kOpenBrackets = QStringLiteral("([{");
const QString kCloseBrackets = QStringLiteral(")]}");
// 编辑器顶部文件名条高度（瑞士规格 6.1：28px，objectName=editorHeader）
constexpr int kHeaderHeight = 28;

// 查找标志：大小写敏感 / 全词匹配统一封装。
QTextDocument::FindFlags findFlags(bool caseSensitive, bool wholeWord) {
  QTextDocument::FindFlags flags;
  if (caseSensitive) flags |= QTextDocument::FindCaseSensitively;
  if (wholeWord) flags |= QTextDocument::FindWholeWords;
  return flags;
}
}  // namespace

CodeEditorView::CodeEditorView(QWidget* parent) : QPlainTextEdit(parent) {
  applyEditorFontAndColor();
  setLineWrapMode(QPlainTextEdit::NoWrap);
  setPlaceholderText(tr("选择左侧题目后在此编写 solution.cpp"));
  setObjectName(QStringLiteral("codeEditor"));

  // 顶部文件名条：显示当前文件名 + 未保存圆点（setWorkspaceDirty 控制）
  headerLabel_ = new QLabel(this);
  headerLabel_->setObjectName(QStringLiteral("editorHeader"));
  headerLabel_->setTextFormat(Qt::RichText);
  headerLabel_->setFixedHeight(kHeaderHeight);
  headerLabel_->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
  applyHeaderStyle();

  lineNumberArea_ = new LineNumberArea(this);

  connect(this, &QPlainTextEdit::blockCountChanged, this,
          &CodeEditorView::updateLineNumberAreaWidth);
  connect(this, &QPlainTextEdit::updateRequest, this, &CodeEditorView::updateLineNumberArea);
  connect(this, &QPlainTextEdit::cursorPositionChanged, this, [this]() {
    matchBrackets();  // 括号配对/未配对提示（内部统一重绘 ExtraSelections）
    lineNumberArea_->update();
  });
  connect(this, &QPlainTextEdit::textChanged, this, [this]() {
    if (loading_) return;
    emit textEdited();
    setWorkspaceDirty(true);
    // 键盘编辑在 keyPressEvent 结束后统一刷新，避免 textChanged + 按键尾各算一次。
    // 输入法、鼠标粘贴等非键盘修改仍在弹窗可见时实时过滤。
    if (popup_->isVisible() && !completionKeyHandling_) refreshCompletion();
  });

  errorLineTimer_.setSingleShot(true);
  errorLineTimer_.setInterval(2500);
  connect(&errorLineTimer_, &QTimer::timeout, this, [this]() {
    errorLine_ = -1;
    updateExtraSelections();
  });

  popup_ = new CompletionPopup(this);
  connect(popup_, &CompletionPopup::candidateAccepted, this,
          [this](const QString&) { acceptCompletion(); });

  // 补全弹窗：编辑器滚动导致光标位置失效时重新定位（文本变化已在 textChanged 中处理）
  connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int) {
    if (popup_->isVisible()) positionCompletionPopup();
  });

  updateLineNumberAreaWidth();
  updateHeaderLabel();
  updateExtraSelections();
}

// 高亮器对象生命周期归编辑器；必须在插件 DLL 卸载前析构（插件管理器生命周期
// 由 Application 保证长于窗口）。
CodeEditorView::~CodeEditorView() {
  // 高亮器析构会解绑 QTextDocument 并可能发出 textChanged；销毁阶段不再触发
  // 自动保存、脏标记或补全刷新，避免访问已进入析构流程的控件和外部提供者。
  loading_ = true;
  if (popup_) popup_->hide();
  qDeleteAll(highlighters_);
  highlighters_.clear();
}

// ============================ 工作区 ============================

void CodeEditorView::loadWorkspace(const QString& solutionPath) {
  QFile file(solutionPath);
  loading_ = true;
  if (file.open(QIODevice::ReadOnly))
    setPlainText(QString::fromUtf8(file.readAll()));
  else
    setPlainText(QString());
  filePath_ = solutionPath;
  loading_ = false;
  document()->setModified(false);
  setWorkspaceDirty(false);
  updateHeaderLabel();  // 文件名变化，即使脏标记未变也要刷新
  emit filePathChanged(filePath_);
  breakpoints_.clear();
  clearDebugLine();
  if (lineNumberArea_) lineNumberArea_->update();
}

void CodeEditorView::save() {
  if (filePath_.isEmpty()) return;
  // 自动保存：无变化不写盘（避免空转触碰文件时间戳）
  if (!document()->isModified()) return;
  QFile file(filePath_);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    LOG_WARN("editor save failed: {}", filePath_.toStdString());
    return;
  }
  file.write(toPlainText().toUtf8());
  document()->setModified(false);
  setWorkspaceDirty(false);
}

bool CodeEditorView::saveIfModified() {
  if (!document()->isModified()) return true;  // 无改动视为已保存
  save();
  return !document()->isModified();
}

void CodeEditorView::setEditable(bool editable) {
  setReadOnly(!editable);
  setPlaceholderText(editable ? tr("选择左侧题目后在此编写 solution.cpp")
                              : tr("从左侧选择题目开始编码"));
}

void CodeEditorView::setWorkspaceDirty(bool dirty) {
  if (workspaceDirty_ == dirty) return;
  workspaceDirty_ = dirty;
  updateHeaderLabel();
}

void CodeEditorView::locateError(const CompileErrorItem& item) {
  if (item.line < 1) return;
  QTextCursor cursor(document()->findBlockByNumber(item.line - 1));
  if (!cursor.isNull()) {
    setTextCursor(cursor);
    centerCursor();
  }
  highlightErrorLine(item.line);
  setFocus();
}

// ============================ 顶部文件名条 ============================

void CodeEditorView::applyHeaderStyle() {
  if (!headerLabel_) return;
  headerLabel_->setStyleSheet(
      QStringLiteral("QLabel#editorHeader { background-color: %1; color: %2; padding: 0 10px;"
                     " font-size: 12px; font-weight: 600; border-bottom: 1px solid %3; }")
          .arg(theme::bg1().name(), theme::text0().name(), theme::bg3().name()));
}

void CodeEditorView::updateHeaderLabel() {
  if (!headerLabel_) return;
  const QString base = QFileInfo(filePath_).fileName();
  const QString name = base.isEmpty() ? QStringLiteral("solution.cpp") : base;
  QString html = QStringLiteral("<span style=\"color:%1;\">%2</span>")
                     .arg(theme::text1().name(), name.toHtmlEscaped());
  if (workspaceDirty_)
    html += QStringLiteral(" <span style=\"color:%1;\">●</span>").arg(theme::solid().name());
  headerLabel_->setText(html);
}

// ============================ 插件接入 ============================

void CodeEditorView::setPluginManager(alg::editor::PluginManager* manager) {
  pluginManager_ = manager;
  completionProviders_.clear();
  if (manager) completionProviders_ = manager->completionProviders();
  rebuildHighlighters();
}

void CodeEditorView::rebuildHighlighters() {
  qDeleteAll(highlighters_);
  highlighters_.clear();
  if (!pluginManager_) return;
  for (alg::editor::ISyntaxHighlightProvider* provider : pluginManager_->highlightProviders())
    if (QSyntaxHighlighter* h = provider->createHighlighter(document())) highlighters_ << h;
  LOG_INFO("editor highlighters rebuilt: {}", highlighters_.size());
}

void CodeEditorView::setFindBar(FindBar* findBar) {
  findBar_ = findBar;
  if (!findBar_) return;
  connect(findBar_, &FindBar::findRequested, this,
          [this](const QString& text, bool cs, bool wholeWord, bool forward) {
            if (forward)
              findNext(text, cs, wholeWord);
            else
              findPrev(text, cs, wholeWord);
          });
  connect(findBar_, &FindBar::replaceCurrentRequested, this, &CodeEditorView::replaceCurrent);
  connect(findBar_, &FindBar::replaceAllRequested, this, &CodeEditorView::replaceAll);
  connect(findBar_, &FindBar::closeRequested, this, [this]() {
    clearFindHighlight();
    setFocus(Qt::OtherFocusReason);  // 关闭后焦点还给编辑器
  });
}

void CodeEditorView::refreshTheme() {
  applyEditorFontAndColor();
  for (QSyntaxHighlighter* h : highlighters_) {
    // reloadColors 已是 slot（H4），invokeMethod 才能跨 QSyntaxHighlighter* 命中
    if (h->metaObject()->indexOfMethod("reloadColors()") >= 0)
      QMetaObject::invokeMethod(h, "reloadColors", Qt::DirectConnection);
    h->rehighlight();
  }
  popup_->refreshTheme();
  applyHeaderStyle();
  updateHeaderLabel();  // 文件名 / 脏标记颜色随主题重取
  lineNumberArea_->update();
  updateExtraSelections();
  viewport()->update();
}

void CodeEditorView::applyAppearance(int pointSize, const QString& fgHex) {
  if (pointSize < 10) pointSize = 10;
  if (pointSize > 24) pointSize = 24;
  editorPointSize_ = pointSize;
  editorFgHex_ = fgHex.trimmed();
  applyEditorFontAndColor();
  updateLineNumberAreaWidth();
}

void CodeEditorView::applyEditorFontAndColor() {
  QFont editorFont;
  editorFont.setFamilies({QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas")});
  editorFont.setPointSize(editorPointSize_);
  setFont(editorFont);
  const QColor fg = editorFgHex_.isEmpty() ? theme::text0() : QColor(editorFgHex_);
  const QString colorName = fg.isValid() ? fg.name() : theme::text0().name();
  setStyleSheet(QStringLiteral("QPlainTextEdit#codeEditor { font-size: %1pt; color: %2; }")
                    .arg(editorPointSize_)
                    .arg(colorName));
}

// ============================ 行号区 ============================

int CodeEditorView::lineNumberAreaWidth() const {
  int digits = 1;
  int max = qMax(1, blockCount());
  while (max >= 10) {
    max /= 10;
    ++digits;
  }
  return 22 + fontMetrics().horizontalAdvance(QLatin1Char('9')) * digits + 8;
}

void CodeEditorView::updateLineNumberAreaWidth() {
  // 顶部留出文件名条高度，避免遮挡首行
  setViewportMargins(lineNumberAreaWidth(), kHeaderHeight, 0, 0);
}

void CodeEditorView::updateLineNumberArea(const QRect& rect, int dy) {
  if (dy)
    lineNumberArea_->scroll(0, dy);
  else
    lineNumberArea_->update(0, rect.y(), lineNumberArea_->width(), rect.height());
  if (rect.contains(viewport()->rect())) updateLineNumberAreaWidth();
}

void CodeEditorView::resizeEvent(QResizeEvent* event) {
  QPlainTextEdit::resizeEvent(event);
  // contentsRect() 为视口尺寸（原点 0,0）；顶部/左侧边距已由 viewportMargins 预留。
  const QRect cr = contentsRect();
  // 文件名条横贯整宽（含行号列），行号区从条下方开始并延伸到视口底。
  headerLabel_->setGeometry(cr.left(), cr.top(), cr.width() + lineNumberAreaWidth(), kHeaderHeight);
  lineNumberArea_->setGeometry(
      QRect(cr.left(), cr.top() + kHeaderHeight, lineNumberAreaWidth(), cr.height()));
}

// ============================ 装饰 ============================

void CodeEditorView::highlightErrorLine(int line) {
  errorLine_ = line - 1;
  errorLineTimer_.start();
  updateExtraSelections();
}

int CodeEditorView::lineNumberAtY(int y) const {
  QTextBlock block = firstVisibleBlock();
  int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
  int bottom = top + qRound(blockBoundingRect(block).height());
  while (block.isValid()) {
    if (y >= top && y < bottom) return block.blockNumber() + 1;
    block = block.next();
    top = bottom;
    bottom = top + qRound(blockBoundingRect(block).height());
  }
  return -1;
}

void CodeEditorView::toggleBreakpoint(int line1Based) {
  if (line1Based < 1) return;
  if (breakpoints_.contains(line1Based))
    breakpoints_.remove(line1Based);
  else
    breakpoints_.insert(line1Based);
  if (lineNumberArea_) lineNumberArea_->update();
  emit breakpointsChanged();
}

void CodeEditorView::setDebugLine(int line1Based) {
  debugLine_ = line1Based > 0 ? line1Based - 1 : -1;
  if (debugLine_ >= 0) {
    QTextBlock block = document()->findBlockByNumber(debugLine_);
    if (block.isValid()) {
      QTextCursor cursor(block);
      setTextCursor(cursor);
      centerCursor();
    }
  }
  updateExtraSelections();
}

void CodeEditorView::clearDebugLine() {
  debugLine_ = -1;
  updateExtraSelections();
}

void CodeEditorView::updateExtraSelections() {
  QList<QTextEdit::ExtraSelection> selections;

  // 当前行
  if (!isReadOnly()) {
    QTextEdit::ExtraSelection currentLine;
    currentLine.cursor = textCursor();
    currentLine.cursor.clearSelection();
    currentLine.format.setProperty(QTextFormat::FullWidthSelection, true);
    currentLine.format.setBackground(theme::codeCurrentLineBg());
    selections << currentLine;
  }

  // 编译错误定位行（2.5s 临时高亮）
  if (errorLine_ >= 0) {
    QTextBlock block = document()->findBlockByNumber(errorLine_);
    if (block.isValid()) {
      QTextEdit::ExtraSelection errorLine;
      errorLine.cursor = QTextCursor(block);
      errorLine.cursor.select(QTextCursor::LineUnderCursor);
      errorLine.format.setBackground(theme::codeErrorLineBg());
      selections << errorLine;
    }
  }

  if (debugLine_ >= 0) {
    QTextBlock block = document()->findBlockByNumber(debugLine_);
    if (block.isValid()) {
      QTextEdit::ExtraSelection debugLine;
      debugLine.cursor = QTextCursor(block);
      debugLine.cursor.select(QTextCursor::LineUnderCursor);
      debugLine.format.setBackground(theme::codeDebugLineBg());
      selections << debugLine;
    }
  }

  // 括号匹配
  if (bracketMatchPos_ >= 0) {
    QTextEdit::ExtraSelection match;
    match.cursor = textCursor();
    match.cursor.setPosition(bracketMatchPos_);
    match.cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
    match.format.setBackground(theme::syntaxBracketMatch());
    selections << match;
  }
  if (bracketErrorPos_ >= 0) {
    QTextEdit::ExtraSelection err;
    err.cursor = textCursor();
    err.cursor.setPosition(bracketErrorPos_);
    err.cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
    err.format.setUnderlineColor(theme::syntaxBracketError());
    err.format.setUnderlineStyle(QTextCharFormat::WaveUnderline);
    selections << err;
  }

  // 查找：文档中所有匹配项一并高亮（不再只靠文本选区，清掉旧 findText_ 死字段用法）
  if (!findText_.isEmpty()) {
    const QTextDocument::FindFlags flags = findFlags(findCaseSensitive_, findWholeWord_);
    QTextCursor cursor(document());
    while (true) {
      QTextCursor found = document()->find(findText_, cursor, flags);
      if (found.isNull()) break;
      QTextEdit::ExtraSelection match;
      match.cursor = found;
      match.format.setBackground(theme::completionSelectedBg());
      selections << match;
      cursor = found;
    }
  }

  setExtraSelections(selections);
}

void CodeEditorView::matchBrackets() {
  bracketMatchPos_ = -1;
  bracketErrorPos_ = -1;
  QTextCursor cursor = textCursor();

  QChar ch;
  int charPos = -1;
  // 优先光标左侧字符，其次右侧
  if (cursor.positionInBlock() > 0) {
    const QChar left = document()->characterAt(cursor.position() - 1);
    if (kOpenBrackets.contains(left) || kCloseBrackets.contains(left)) {
      ch = left;
      charPos = cursor.position() - 1;
    }
  }
  if (ch.isNull()) {
    const QChar right = document()->characterAt(cursor.position());
    if (kOpenBrackets.contains(right) || kCloseBrackets.contains(right)) {
      ch = right;
      charPos = cursor.position();
    }
  }
  if (ch.isNull()) {
    updateExtraSelections();
    return;
  }

  const bool forward = kOpenBrackets.contains(ch);
  const QChar target =
      forward ? kCloseBrackets.at(kOpenBrackets.indexOf(ch))
              : kOpenBrackets.at(kCloseBrackets.indexOf(ch));

  int depth = 0;
  if (forward) {
    for (int i = charPos + 1; i < document()->characterCount(); ++i) {
      const QChar c = document()->characterAt(i);
      if (c == ch) {
        ++depth;
      } else if (c == target) {
        if (depth == 0) {  // 首个配对即目标
          bracketMatchPos_ = i;
          updateExtraSelections();
          return;
        }
        --depth;
      }
    }
    bracketErrorPos_ = charPos;
  } else {
    for (int i = charPos - 1; i >= 0; --i) {
      const QChar c = document()->characterAt(i);
      if (c == ch) {
        ++depth;
      } else if (c == target) {
        if (depth == 0) {
          bracketMatchPos_ = i;
          updateExtraSelections();
          return;
        }
        --depth;
      }
    }
    bracketErrorPos_ = charPos;
  }
  updateExtraSelections();
}

// ============================ 按键 ============================

void CodeEditorView::keyPressEvent(QKeyEvent* event) {
  if (event->key() == Qt::Key_F9) {
    toggleBreakpoint(textCursor().blockNumber() + 1);
    event->accept();
    return;
  }
  // 补全菜单可见：导航/接受按键优先（键盘焦点始终留在编辑器，neovim 风格）
  if (popup_->isVisible()) {
    switch (event->key()) {
      case Qt::Key_Up:
        popup_->selectNext(-1);
        event->accept();
        return;
      case Qt::Key_Down:
        popup_->selectNext(1);
        event->accept();
        return;
      case Qt::Key_PageUp:
        popup_->selectNext(-5);
        event->accept();
        return;
      case Qt::Key_PageDown:
        popup_->selectNext(5);
        event->accept();
        return;
      case Qt::Key_Tab:
      case Qt::Key_Return:
      case Qt::Key_Enter:
        acceptCompletion();
        event->accept();
        return;
      case Qt::Key_Escape:
        dismissCompletion();
        event->accept();
        return;
      default:
        break;
    }
    if (event->modifiers() & Qt::ControlModifier &&
        (event->key() == Qt::Key_N || event->key() == Qt::Key_P)) {
      popup_->selectNext(event->key() == Qt::Key_N ? 1 : -1);
      event->accept();
      return;
    }
  }

  // Ctrl+Enter → 提交（PRD 20.2 / TDD 7.3）；补全弹窗可见时上面 Enter 分支已优先选候选
  if ((event->modifiers() & Qt::ControlModifier) &&
      (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)) {
    emit submitRequested();
    event->accept();
    return;
  }

  // 手动补全：Ctrl+Space（token 为空也可触发，列出全部候选）
  if (event->key() == Qt::Key_Space && (event->modifiers() & Qt::ControlModifier)) {
    triggerCompletion(true);
    event->accept();
    return;
  }

  switch (event->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
      handleEnterKey();
      event->accept();
      return;
    case Qt::Key_BraceRight:
      QPlainTextEdit::keyPressEvent(event);
      handleClosingBraceKey();
      return;
    case Qt::Key_Tab:
      handleTabKey(false);
      event->accept();
      return;
    case Qt::Key_Backtab:
      handleTabKey(true);
      event->accept();
      return;
    default:
      break;
  }

  // 文档更新期间暂停 textChanged 的补全刷新；按键处理结束后统一计算一次。
  const QScopedValueRollback<bool> keyHandling(completionKeyHandling_, true);
  QPlainTextEdit::keyPressEvent(event);

  // 普通字符输入、Backspace/Delete（含删除选区/单词）都立即重估候选；弹窗已关闭
  // 时也执行，避免删除到较短前缀后仍需再输入一个字符才能重新弹出。
  const bool deletion = event->key() == Qt::Key_Backspace || event->key() == Qt::Key_Delete;
  const bool printable = !event->text().isEmpty() && event->text().at(0).isPrint() &&
                         !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier));
  if (deletion || printable) triggerCompletion(false);
}

void CodeEditorView::focusOutEvent(QFocusEvent* event) {
  // 失焦时关闭补全弹窗（不抢回焦点，避免打断用户切窗）。
  // 弹窗（Qt::Popup）显示/关闭本身也会触发焦点转移，用 PopupFocusReason 排除，避免刚弹出即被关闭。
  if (popup_->isVisible() && event->reason() != Qt::PopupFocusReason) {
    completionManual_ = false;
    popup_->hide();
  }
  QPlainTextEdit::focusOutEvent(event);
}

// ============================ 自动缩进 ============================

int CodeEditorView::nextLineIndent(const QString& prevLineText, int indentWidth) {
  int indent = 0;
  for (const QChar ch : prevLineText) {
    if (ch == QLatin1Char(' '))
      ++indent;
    else if (ch == QLatin1Char('\t'))
      indent += indentWidth;
    else
      break;
  }
  if (prevLineText.trimmed().endsWith(QLatin1Char('{'))) indent += indentWidth;
  return indent;
}

void CodeEditorView::handleEnterKey() {
  QTextCursor cursor = textCursor();
  const QString prevLine = cursor.block().text();
  const int indent = nextLineIndent(prevLine, indentWidth_);
  cursor.beginEditBlock();
  cursor.insertText(QStringLiteral("\n") + QString(indent, QLatin1Char(' ')));
  cursor.endEditBlock();
  setTextCursor(cursor);
  ensureCursorVisible();
}

void CodeEditorView::handleClosingBraceKey() {
  // '}' 已插入；若本行仅由空白 + '}' 构成，回退一级缩进（自动缩进收尾）
  QTextCursor cursor = textCursor();
  const QTextBlock block = cursor.block();
  const QString text = block.text();
  const QString trimmed = text.trimmed();
  if (!trimmed.startsWith(QLatin1Char('}'))) return;
  if (!text.left(cursor.positionInBlock() - 1).trimmed().isEmpty()) return;

  int indent = 0;
  for (const QChar ch : text) {
    if (ch == QLatin1Char(' '))
      ++indent;
    else
      break;
  }
  indent = qMax(0, indent - indentWidth_);

  QTextCursor lineCursor(block);
  lineCursor.select(QTextCursor::LineUnderCursor);
  lineCursor.insertText(QString(indent, QLatin1Char(' ')) + trimmed);
  setTextCursor(lineCursor);
}

void CodeEditorView::handleTabKey(bool shift) {
  QTextCursor cursor = textCursor();
  if (cursor.hasSelection()) {
    indentSelection(!shift);
    return;
  }
  if (shift) {
    // 无选区 Shift+Tab：当前行减少一级缩进
    QTextBlock block = cursor.block();
    QString text = block.text();
    int remove = 0;
    while (remove < text.size() && remove < indentWidth_ && text.at(remove) == QLatin1Char(' '))
      ++remove;
    if (remove == 0) return;
    QTextCursor lineCursor(block);
    lineCursor.movePosition(QTextCursor::StartOfBlock);
    lineCursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor, remove);
    lineCursor.removeSelectedText();
    return;
  }
  cursor.insertText(QString(indentWidth_, QLatin1Char(' ')));
}

void CodeEditorView::indentSelection(bool add) {
  QTextCursor cursor = textCursor();
  const int selectionStart = cursor.selectionStart();
  const int selectionEnd = cursor.selectionEnd();

  cursor.beginEditBlock();
  cursor.setPosition(selectionStart);
  const int firstBlock = cursor.block().blockNumber();
  cursor.setPosition(selectionEnd);
  int lastBlock = cursor.block().blockNumber();
  // 选区结束恰在行首（该行无选中字符）→ 不缩进该行
  if (cursor.positionInBlock() == 0 && lastBlock > firstBlock) --lastBlock;

  for (int b = firstBlock; b <= lastBlock; ++b) {
    QTextBlock block = document()->findBlockByNumber(b);
    QTextCursor lineCursor(block);
    lineCursor.movePosition(QTextCursor::StartOfBlock);
    lineCursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    QString line = lineCursor.selectedText();
    if (add) {
      line = QString(indentWidth_, QLatin1Char(' ')) + line;
    } else {
      int remove = 0;
      while (remove < line.size() && remove < indentWidth_ &&
             line.at(remove) == QLatin1Char(' '))
        ++remove;
      if (remove > 0) line.remove(0, remove);
    }
    lineCursor.insertText(line);
  }
  cursor.endEditBlock();

  // 重新选中整个缩进区间
  QTextCursor reselect(document());
  reselect.setPosition(selectionStart);
  reselect.setPosition(qMin(selectionEnd, document()->characterCount() - 1),
                       QTextCursor::KeepAnchor);
  setTextCursor(reselect);
}

// ============================ 补全 ============================

QString CodeEditorView::completionPrefix() const {
  QTextCursor cursor = textCursor();
  int pos = cursor.position();
  while (pos > 0) {
    const QChar ch = document()->characterAt(pos - 1);
    if (ch.isLetterOrNumber() || ch == QLatin1Char('_'))
      --pos;
    else
      break;
  }
  return toPlainText().mid(pos, cursor.position() - pos);
}

bool CodeEditorView::completionVisible() const {
  return popup_->isVisible();
}

void CodeEditorView::triggerCompletion(bool manual) {
  completionManual_ = manual;
  refreshCompletion();
}

void CodeEditorView::refreshCompletion() {
  if (completionProviders_.isEmpty()) return;
  completionPrefix_ = completionPrefix();
  const auto context = alg::editor::CppCompletionEngine::analyzeContext(
      toPlainText(), textCursor().position());
  const bool scopedAccess = context.memberAccess || !context.qualifier.isEmpty();
  // 普通标识符从两个字符开始提示；成员访问和 std:: 是明确的补全意图，空前缀即可提示。
  if (!completionManual_ && completionPrefix_.size() < 2 && !scopedAccess) {
    dismissCompletion();
    return;
  }

  const QVector<alg::editor::CompletionCandidate> candidates =
      alg::editor::CppCompletionEngine::filterAndSort(collectCandidates(), completionPrefix_);
  LOG_DEBUG("completion refresh: prefix='{}' candidates={}", completionPrefix_.toStdString(),
            candidates.size());
  if (candidates.isEmpty()) {
    dismissCompletion();
    return;
  }
  popup_->setCandidates(candidates, completionPrefix_.size());
  popup_->selectFirst();
  popup_->setFixedSize(qMax(360, lineNumberAreaWidth() + 240), popup_->visibleRows() * 26 + 2);
  // 先定位再显示；Popup 首次 show 前也必须 move，否则会落在屏幕 (0,0)
  positionCompletionPopup();
  popup_->show();
  positionCompletionPopup();
}

void CodeEditorView::positionCompletionPopup() {
  if (!popup_) return;
  const QRect cr = cursorRect();
  // cursorRect 相对 viewport；再映射到屏幕坐标供 Qt::Popup 使用
  QPoint pos = viewport()->mapToGlobal(cr.bottomLeft());
  pos.ry() += 2;
  // 尽量不超出当前屏：贴底时翻到光标上方
  if (const QScreen* screen = QGuiApplication::screenAt(pos)) {
    const QRect avail = screen->availableGeometry();
    if (pos.y() + popup_->height() > avail.bottom())
      pos.setY(viewport()->mapToGlobal(cr.topLeft()).y() - popup_->height() - 2);
    if (pos.x() + popup_->width() > avail.right())
      pos.setX(qMax(avail.left(), avail.right() - popup_->width()));
    if (pos.x() < avail.left()) pos.setX(avail.left());
  }
  popup_->move(pos);
}

void CodeEditorView::acceptCompletion() {
  const QString text = popup_->currentText();
  if (text.isEmpty()) {
    dismissCompletion();
    return;
  }
  const int cursorOffset = popup_->currentCursorOffset();  // -1 = 文本末尾
  QTextCursor cursor = textCursor();
  const int prefixStart = qMax(0, cursor.position() - completionPrefix_.size());
  cursor.setPosition(prefixStart);
  cursor.setPosition(prefixStart + completionPrefix_.size(), QTextCursor::KeepAnchor);
  cursor.insertText(text);
  // 代码片段：按候选的 cursorOffset 定位光标（$0 占位符位置）
  if (cursorOffset >= 0) cursor.setPosition(prefixStart + cursorOffset);
  setTextCursor(cursor);
  dismissCompletion();
}

void CodeEditorView::dismissCompletion() {
  completionManual_ = false;
  if (popup_->isVisible()) popup_->hide();
  // 弹窗（Qt::Popup）显示会临时改变焦点归属，关闭后确保焦点回到编辑器继续输入
  setFocus(Qt::OtherFocusReason);
}

QVector<alg::editor::CompletionCandidate> CodeEditorView::collectCandidates() const {
  alg::editor::CompletionRequest request;
  request.fullText = toPlainText();
  request.cursorPos = textCursor().position();
  request.lineNumber = textCursor().blockNumber();
  QVector<alg::editor::CompletionCandidate> all;
  for (alg::editor::ICompletionProvider* provider : completionProviders_)
    all += provider->complete(request);
  return all;
}

// ============================ 查找 / 替换 ============================

void CodeEditorView::findNext(const QString& text, bool caseSensitive, bool wholeWord) {
  if (text.isEmpty()) return;
  updateFindHighlights(text, caseSensitive, wholeWord);
  const QTextDocument::FindFlags flags = findFlags(caseSensitive, wholeWord);
  QTextCursor cursor = textCursor();
  QTextCursor found = document()->find(text, cursor, flags);
  const int total = countMatches(text, caseSensitive, wholeWord);
  if (found.isNull()) {
    // 从头环绕
    QTextCursor wrap(document());
    found = document()->find(text, wrap, flags);
    if (found.isNull()) {
      if (findBar_) findBar_->setMatchStatus(0, 0);
      clearFindHighlight();
      return;
    }
  }
  setTextCursor(found);
  centerCursor();
  if (findBar_)
    findBar_->setMatchStatus(
        matchIndexBefore(text, caseSensitive, wholeWord, found.selectionStart()), total);
}

void CodeEditorView::findPrev(const QString& text, bool caseSensitive, bool wholeWord) {
  if (text.isEmpty()) return;
  updateFindHighlights(text, caseSensitive, wholeWord);
  QTextDocument::FindFlags flags = QTextDocument::FindBackward | findFlags(caseSensitive, wholeWord);
  QTextCursor cursor = textCursor();
  cursor.movePosition(QTextCursor::Left);
  QTextCursor found = document()->find(text, cursor, flags);
  const int total = countMatches(text, caseSensitive, wholeWord);
  if (found.isNull()) {
    QTextCursor wrap(document());
    wrap.movePosition(QTextCursor::End);
    found = document()->find(text, wrap, flags);
    if (found.isNull()) {
      if (findBar_) findBar_->setMatchStatus(0, 0);
      clearFindHighlight();
      return;
    }
  }
  setTextCursor(found);
  centerCursor();
  if (findBar_)
    findBar_->setMatchStatus(
        matchIndexBefore(text, caseSensitive, wholeWord, found.selectionStart()), total);
}

void CodeEditorView::replaceCurrent(const QString& text, const QString& replacement,
                                    bool caseSensitive, bool wholeWord) {
  if (text.isEmpty()) return;
  QTextCursor cursor = textCursor();
  // 若当前选中文本即目标 → 直接替换；否则先找下一个
  const QString selected = cursor.selectedText();
  const QTextDocument::FindFlags flags = findFlags(caseSensitive, wholeWord);
  if (selected != text) {
    QTextCursor found = document()->find(text, cursor, flags);
    if (found.isNull()) {
      if (findBar_) findBar_->setMatchStatus(0, 0);
      return;
    }
    cursor = found;
  }
  cursor.insertText(replacement);
  setTextCursor(cursor);
  findNext(text, caseSensitive, wholeWord);
}

void CodeEditorView::replaceAll(const QString& text, const QString& replacement,
                                bool caseSensitive, bool wholeWord) {
  if (text.isEmpty()) return;
  const QTextDocument::FindFlags flags = findFlags(caseSensitive, wholeWord);
  int count = 0;
  QTextCursor cursor(document());
  while (true) {
    QTextCursor found = document()->find(text, cursor, flags);
    if (found.isNull()) break;
    found.insertText(replacement);
    cursor = found;
    ++count;
  }
  clearFindHighlight();
  if (findBar_) findBar_->setMatchStatus(0, 0);
  LOG_INFO("replace all: '{}' → '{}' x{}", text.toStdString(), replacement.toStdString(),
           count);
}

void CodeEditorView::clearFindHighlight() {
  findText_.clear();
  findCaseSensitive_ = false;
  findWholeWord_ = false;
  updateExtraSelections();
}

int CodeEditorView::countMatches(const QString& text, bool caseSensitive, bool wholeWord) const {
  int count = 0;
  const QTextDocument::FindFlags flags = findFlags(caseSensitive, wholeWord);
  QTextCursor cursor(document());
  while (true) {
    QTextCursor found = document()->find(text, cursor, flags);
    if (found.isNull()) break;
    cursor = found;
    ++count;
  }
  return count;
}

// 位置 position 之前（含该匹配起点）共有几处匹配 → 当前匹配序号（1-based）
int CodeEditorView::matchIndexBefore(const QString& text, bool caseSensitive, bool wholeWord,
                                     int position) const {
  int count = 0;
  const QTextDocument::FindFlags flags = findFlags(caseSensitive, wholeWord);
  QTextCursor cursor(document());
  while (true) {
    QTextCursor found = document()->find(text, cursor, flags);
    if (found.isNull() || found.selectionStart() >= position) break;
    ++count;
    cursor = found;
  }
  return count + 1;
}

void CodeEditorView::updateFindHighlights(const QString& text, bool caseSensitive,
                                          bool wholeWord) {
  findText_ = text;
  findCaseSensitive_ = caseSensitive;
  findWholeWord_ = wholeWord;
  updateExtraSelections();
}

}  // namespace alg
