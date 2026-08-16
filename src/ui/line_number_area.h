#pragma once

#include <QWidget>

namespace alg {

class CodeEditorView;

// 行号区（TDD 7.1 编辑器增强）：与 QPlainTextEdit 经典行号区实现一致，
// 由 CodeEditorView 布局在 viewport 左侧；当前行以强调色 + 加粗显示。
class LineNumberArea : public QWidget {
  Q_OBJECT

 public:
  explicit LineNumberArea(CodeEditorView* editor);

  QSize sizeHint() const override;

 protected:
  void paintEvent(QPaintEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;

 private:
  CodeEditorView* editor_ = nullptr;
};

}  // namespace alg
