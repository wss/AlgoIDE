#pragma once

#include <QMainWindow>

class QAction;
class QEvent;
class QObject;
class QSplitter;
class QTabWidget;
class QToolButton;

namespace alg {
class ProblemsPanel;
class ProblemDetailPanel;
class CodeEditorView;
class OutputPanel;
class TestPanel;
class SubmitPanel;
class ErrorBanner;
class ToolchainOverlay;
class StatusBar;
class FindBar;
class LogPanel;

namespace ui {
class LoginWidget;
}
}  // namespace alg

// 主窗口（TDD 7.1）：QSplitter[ 题目 | 编辑器 | 详情 ] + 底部 QTabWidget[ 输出 | 测试 | 提交 | 日志 ]。
// 数据由 Application 经信号注入（TDD 6.12.3），本类不直接持有核心服务。
// 快捷键与 PRD 20.2 / TDD 7.3 对齐：F6 编译运行、F7 本地测试、Ctrl+Enter 提交、
// Ctrl+S 保存、Ctrl+F 查找、Ctrl+H 替换、Ctrl+Tab 切换底部面板。
class MainWindow : public QMainWindow {
  Q_OBJECT

 public:
  explicit MainWindow(QWidget* parent = nullptr);

  alg::ProblemsPanel* problemsPanel() const;
  alg::ProblemDetailPanel* detailPanel() const;
  alg::CodeEditorView* editor() const;
  alg::OutputPanel* outputPanel() const;
  alg::TestPanel* testPanel() const;
  alg::SubmitPanel* submitPanel() const;
  alg::ui::LoginWidget* loginWidget() const;
  alg::ErrorBanner* errorBanner() const;
  alg::ToolchainOverlay* toolchainOverlay() const;
  alg::LogPanel* logPanel() const;

 public slots:
  void setSessionStatus(const QString& username);
  void setToolchainStatus(const QString& text);
  void setNetworkStatus(const QString& text);
  void setNetworkErrorActive(bool active);

 signals:
  void loginRequested();
  void logoutRequested();
  void networkRetryRequested();
  void runRequested(const QString& customInput);
  void testRequested();
  // 提交请求；参数 = 是否先跑本地测试（PRD 8.6 默认开启，可跳过）
  void submitRequested(bool runLocalTestFirst);

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  void buildUi();
  void buildMenuAndShortcuts();
  void updateAccountButtonIcon(bool networkError);
  void cycleBottomTab(int delta);

  alg::ProblemsPanel* problemsPanel_ = nullptr;
  alg::ProblemDetailPanel* detailPanel_ = nullptr;
  alg::CodeEditorView* editor_ = nullptr;
  alg::OutputPanel* outputPanel_ = nullptr;
  alg::TestPanel* testPanel_ = nullptr;
  alg::SubmitPanel* submitPanel_ = nullptr;
  alg::ui::LoginWidget* loginWidget_ = nullptr;
  alg::ErrorBanner* errorBanner_ = nullptr;
  alg::ToolchainOverlay* toolchainOverlay_ = nullptr;
  alg::StatusBar* statusBar_ = nullptr;
  alg::FindBar* findBar_ = nullptr;
  alg::LogPanel* logPanel_ = nullptr;
  QSplitter* topSplitter_ = nullptr;
  QSplitter* verticalSplitter_ = nullptr;
  QTabWidget* bottomTabs_ = nullptr;
  QToolButton* accountButton_ = nullptr;
  QAction* loginAction_ = nullptr;
  QAction* logoutAction_ = nullptr;
  QAction* retryNetworkAction_ = nullptr;
  QAction* runAction_ = nullptr;
  QAction* testAction_ = nullptr;
  QAction* submitAction_ = nullptr;
};
