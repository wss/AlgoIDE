#pragma once

#include <QStringList>
#include <QWidget>

#include "core/compile_error.h"

class QComboBox;
class QLabel;
class QListView;
class QPlainTextEdit;
class QPushButton;
class QTabWidget;

namespace alg {

struct ProblemDetail;
class ErrorListModel;
struct BuildResult;
struct RunResult;

// 原生输出面板：自定义输入 + 输出/编译页 + 可点击错误列表。
// 运行、编译、调试与示例输入的对外行为保持不变。
class OutputPanel : public QWidget {
  Q_OBJECT

 public:
  explicit OutputPanel(QWidget* parent = nullptr);
  ~OutputPanel() override = default;

  void showCompiling();
  void showRunning(const QString& modeText = {});
  void showBuildResult(const BuildResult& result);
  void showRunResult(const RunResult& result, const QString& modeText = {});
  void beginDebugOutput();
  void appendOutput(const QString& text);
  QString customInput() const;
  QString customInputDraft() const;
  void setCustomInput(const QString& text);
  void setProblemExample(const ProblemDetail& detail);
  void setExampleInput(const QString& text);
  void beginProblemLoading();
  void finishProblemLoading();
  void fillExampleInput(int index);
  void refreshTheme();

 signals:
  void errorClicked(alg::CompileErrorItem item);
  void customInputEdited();

 private:
  void updateExampleUi();
  void acceptExampleInput();
  QString currentExampleInput() const;
  bool eventFilter(QObject* watched, QEvent* event) override;

  QLabel* inputLabel_ = nullptr;
  QLabel* exampleHint_ = nullptr;
  QComboBox* exampleCombo_ = nullptr;
  QPushButton* exampleButton_ = nullptr;
  QPushButton* clearButton_ = nullptr;
  QPlainTextEdit* inputEdit_ = nullptr;
  QPlainTextEdit* outputView_ = nullptr;
  QPlainTextEdit* buildView_ = nullptr;
  QTabWidget* tabs_ = nullptr;
  QListView* errorList_ = nullptr;
  QStringList exampleInputs_;
  int exampleIndex_ = 0;
  bool examplesLoading_ = false;
  ErrorListModel* errorModel_ = nullptr;
};

}  // namespace alg
