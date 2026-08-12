#pragma once

#include <QWidget>

#include "core/compile_error.h"

class QListView;
class QPlainTextEdit;
class QTabWidget;

namespace alg {

class ErrorListModel;
struct BuildResult;
struct RunResult;

// 输出面板（TDD 7.1 / 6.12.2）：自定义输入 + 运行输出 + 编译错误列表。
class OutputPanel : public QWidget {
  Q_OBJECT

 public:
  explicit OutputPanel(QWidget* parent = nullptr);

  void showRunResult(const RunResult& result);
  void showBuildResult(const BuildResult& result);
  QString customInput() const;
  void setCustomInput(const QString& text);

 signals:
  void errorClicked(alg::CompileErrorItem item);

 private:
  QPlainTextEdit* inputEdit_ = nullptr;
  QPlainTextEdit* outputView_ = nullptr;
  QTabWidget* tabs_ = nullptr;
  QListView* errorList_ = nullptr;
  ErrorListModel* errorModel_ = nullptr;
};

}  // namespace alg
