#include "ui/code_editor_view.h"

#include <QFile>
#include <QFont>
#include <QTextBlock>
#include <QTextCursor>
#include <QTimer>

#include "infra/log_service.h"
#include "ui/theme_palette.h"

namespace alg {

CodeEditorView::CodeEditorView(QWidget* parent) : QPlainTextEdit(parent) {
  QFont editorFont;
  editorFont.setFamilies({QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas")});
  editorFont.setPointSize(12);
  setFont(editorFont);
  setLineWrapMode(QPlainTextEdit::NoWrap);
  setPlaceholderText(tr("选择左侧题目后在此编写 solution.cpp"));
  connect(this, &QPlainTextEdit::textChanged, this, [this]() {
    if (!loading_) emit textEdited();
  });
}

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
}

void CodeEditorView::save() {
  if (filePath_.isEmpty()) return;
  QFile file(filePath_);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    LOG_WARN("editor save failed: {}", filePath_.toStdString());
    return;
  }
  file.write(toPlainText().toUtf8());
  document()->setModified(false);
}

void CodeEditorView::locateError(const CompileErrorItem& item) {
  if (item.line < 1) return;
  QTextCursor cursor(document()->findBlockByNumber(item.line - 1));
  if (!cursor.isNull()) {
    setTextCursor(cursor);
    centerCursor();
  }
  highlightLine(item.line);
  setFocus();
}

void CodeEditorView::highlightLine(int line) {
  QTextBlock block = document()->findBlockByNumber(line - 1);
  if (!block.isValid()) return;
  QTextEdit::ExtraSelection selection;
  selection.cursor = QTextCursor(block);
  selection.cursor.select(QTextCursor::LineUnderCursor);
  selection.format.setBackground(theme::bg3());
  QList<QTextEdit::ExtraSelection> selections{selection};
  setExtraSelections(selections);
  QTimer::singleShot(2500, this, [this]() { setExtraSelections({}); });
}

}  // namespace alg
