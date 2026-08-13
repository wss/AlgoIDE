#pragma once

#include <QMainWindow>

class QAction;
class QEvent;
class QObject;
class QSplitter;
class QToolButton;

namespace alg {
class ProblemsPanel;
class ProblemDetailPanel;
class CodeEditorView;
class OutputPanel;
class TestPanel;
class ErrorBanner;
class ToolchainOverlay;
class StatusBar;

namespace ui {
class LoginWidget;
}
}  // namespace alg

// 主窗口（TDD 7.1）：QSplitter[ 题目 | 编辑器 | 详情 ] + 底部 QTabWidget[ 输出 | 测试 ]。
// 数据由 Application 经信号注入（TDD 6.12.3），本类不直接持有核心服务。
class MainWindow : public QMainWindow {
  Q_OBJECT

 public:
  explicit MainWindow(QWidget* parent = nullptr);

  alg::ProblemsPanel* problemsPanel() const;
  alg::ProblemDetailPanel* detailPanel() const;
  alg::CodeEditorView* editor() const;
  alg::OutputPanel* outputPanel() const;
  alg::TestPanel* testPanel() const;
  alg::ui::LoginWidget* loginWidget() const;
  alg::ErrorBanner* errorBanner() const;
  alg::ToolchainOverlay* toolchainOverlay() const;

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

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  void buildUi();
  void updateAccountButtonIcon(bool networkError);

  alg::ProblemsPanel* problemsPanel_ = nullptr;
  alg::ProblemDetailPanel* detailPanel_ = nullptr;
  alg::CodeEditorView* editor_ = nullptr;
  alg::OutputPanel* outputPanel_ = nullptr;
  alg::TestPanel* testPanel_ = nullptr;
  alg::ui::LoginWidget* loginWidget_ = nullptr;
  alg::ErrorBanner* errorBanner_ = nullptr;
  alg::ToolchainOverlay* toolchainOverlay_ = nullptr;
  alg::StatusBar* statusBar_ = nullptr;
  QSplitter* topSplitter_ = nullptr;
  QSplitter* verticalSplitter_ = nullptr;
  QToolButton* accountButton_ = nullptr;
  QAction* loginAction_ = nullptr;
  QAction* logoutAction_ = nullptr;
  QAction* retryNetworkAction_ = nullptr;
};
