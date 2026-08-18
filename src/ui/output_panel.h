#pragma once

#include <QWidget>

#include "core/compile_error.h"

class QLabel;
class QPlainTextEdit;
class QQuickWidget;

namespace alg {

class ErrorListModel;
class OutputPanelBridge;
class OutputTextModel;
class QmlTheme;
struct BuildResult;
struct RunResult;

// 输出面板（TDD 7.1 / 6.12.2）：自定义输入仍为 QWidget；
// 「输出」/「编译」只读区为 QML（P2a）。错误列表点击定位编辑器。
class OutputPanel : public QWidget {
  Q_OBJECT

 public:
  explicit OutputPanel(QWidget* parent = nullptr);
  ~OutputPanel() override;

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
  void setupQuickView();

  QLabel* inputLabel_ = nullptr;
  QPlainTextEdit* inputEdit_ = nullptr;
  QQuickWidget* quickView_ = nullptr;
  OutputTextModel* runModel_ = nullptr;
  OutputTextModel* buildModel_ = nullptr;
  ErrorListModel* errorModel_ = nullptr;
  OutputPanelBridge* outputBridge_ = nullptr;
  QmlTheme* qmlTheme_ = nullptr;
};

}  // namespace alg
