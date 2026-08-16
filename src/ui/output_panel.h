#pragma once

#include <QWidget>

#include "core/compile_error.h"

class QLabel;
class QListView;
class QPlainTextEdit;
class QTabWidget;

namespace alg {

class ErrorListModel;
struct BuildResult;
struct RunResult;

// 输出面板（TDD 7.1 / 6.12.2）：自定义输入 + 「输出」页（运行结果）+
// 「编译」页（原始编译器输出 + 可点击错误列表，现代 IDE 风格，M3）。
class OutputPanel : public QWidget {
  Q_OBJECT

 public:
  explicit OutputPanel(QWidget* parent = nullptr);

  // 编译开始 / 运行开始：给两个页各一个进行中状态，避免界面“毫无反应”。
  void showCompiling();
  // modeText：运行模式说明（单用例 / 批量），展示在输出页头部。
  void showRunning(const QString& modeText = {});
  // 编译结束：无论成败都刷新「编译」页（g++ 原始输出 + 错误列表）；失败切到编译页。
  void showBuildResult(const BuildResult& result);
  // 运行结束：刷新「输出」页并切换过去。
  void showRunResult(const RunResult& result, const QString& modeText = {});
  void beginDebugOutput();
  void appendOutput(const QString& text);
  QString customInput() const;
  void setCustomInput(const QString& text);
  // 主题切换：重设内联固化过的颜色（M16）
  void refreshTheme();

 signals:
  void errorClicked(alg::CompileErrorItem item);

 private:
  QLabel* inputLabel_ = nullptr;
  QPlainTextEdit* inputEdit_ = nullptr;
  QPlainTextEdit* outputView_ = nullptr;
  QPlainTextEdit* buildView_ = nullptr;
  QTabWidget* tabs_ = nullptr;
  QListView* errorList_ = nullptr;
  ErrorListModel* errorModel_ = nullptr;
};

}  // namespace alg
