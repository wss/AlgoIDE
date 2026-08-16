#include "ui/line_number_area.h"

#include <QMouseEvent>
#include <QPainter>
#include <QTextBlock>

#include "ui/code_editor_view.h"
#include "ui/theme_palette.h"

namespace alg {

LineNumberArea::LineNumberArea(CodeEditorView* editor) : QWidget(editor), editor_(editor) {}

QSize LineNumberArea::sizeHint() const {
  return QSize(editor_->lineNumberAreaWidth(), 0);
}

void LineNumberArea::paintEvent(QPaintEvent* event) {
  QPainter painter(this);
  painter.fillRect(event->rect(), theme::codeGutterBg());

  QTextBlock block = editor_->firstVisibleBlock();
  int blockNumber = block.blockNumber();
  int top = qRound(editor_->blockBoundingGeometry(block)
                       .translated(editor_->contentOffset())
                       .top());
  int bottom = top + qRound(editor_->blockBoundingRect(block).height());
  const int currentLine = editor_->textCursor().blockNumber();

  QFont normal = font();
  QFont bold = font();
  bold.setBold(true);

  while (block.isValid() && top <= event->rect().bottom()) {
    if (block.isVisible() && bottom >= event->rect().top()) {
      if (editor_->hasBreakpoint(blockNumber + 1)) {
        painter.setBrush(theme::codeBreakpoint());
        painter.setPen(Qt::NoPen);
        const int d = qMin(10, fontMetrics().height() - 2);
        painter.drawEllipse(3, top + (fontMetrics().height() - d) / 2, d, d);
      }
      const QString number = QString::number(blockNumber + 1);
      if (blockNumber == currentLine) {
        painter.setFont(bold);
        painter.setPen(theme::lineAccent());
      } else {
        painter.setFont(normal);
        painter.setPen(theme::codeGutterFg());
      }
      painter.drawText(0, top, width() - 8, fontMetrics().height(), Qt::AlignRight, number);
    }
    block = block.next();
    top = bottom;
    bottom = top + qRound(editor_->blockBoundingRect(block).height());
    ++blockNumber;
  }

  // 右缘发丝分隔
  painter.setPen(theme::bg3());
  painter.drawLine(width() - 1, event->rect().top(), width() - 1, event->rect().bottom());
}

void LineNumberArea::mousePressEvent(QMouseEvent* event) {
  if (event->button() == Qt::LeftButton) {
    const int line = editor_->lineNumberAtY(event->position().y());
    if (line > 0) editor_->toggleBreakpoint(line);
    event->accept();
    return;
  }
  QWidget::mousePressEvent(event);
}

}  // namespace alg
