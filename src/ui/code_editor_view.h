#pragma once

#include <QPlainTextEdit>

#include "core/compile_error.h"

namespace alg {

// 代码编辑器（TDD 7.1）：V0.1 以 QPlainTextEdit 兜底实现，
// QScintilla（语法高亮/折叠）列为 P1 增强，接口不变。
class CodeEditorView : public QPlainTextEdit {
  Q_OBJECT

 public:
  explicit CodeEditorView(QWidget* parent = nullptr);

  void loadWorkspace(const QString& solutionPath);
  void save();
  QString currentFilePath() const { return filePath_; }
  void locateError(const CompileErrorItem& item);

 signals:
  void textEdited();

 private:
  void highlightLine(int line);

  QString filePath_;
  bool loading_ = false;
};

}  // namespace alg
