#pragma once

#include <QMainWindow>

#include "core/debugger_service.h"

class QAction;
class QCloseEvent;
class QEvent;
class QMoveEvent;
class QResizeEvent;
class QLabel;
class QNetworkAccessManager;
class QNetworkReply;
class QObject;
class QPixmap;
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
class DebugPanel;

namespace ui {
class LoginWidget;
}
}  // namespace alg

// 主窗口（TDD 7.1）：QSplitter[ 题目 | 编辑器 | 详情 ] + 底部 QTabWidget[ 输出 | 测试 | 提交 | 日志 ]。
// 数据由 Application 经信号注入（TDD 6.12.3），本类不直接持有核心服务。
// 快捷键：F5 调试、Shift+F5 停止调试、F6 编译运行、F7 本地测试、F9 断点、
// F10 单步、F11 步入、Shift+F11 步出、Ctrl+Enter 提交、Ctrl+S 保存、
// Ctrl+F 查找、Ctrl+H 替换、Ctrl+Tab 切换底部面板。
class MainWindow : public QMainWindow {
  Q_OBJECT

 public:
  // 底栏 Tab / 焦点策略（交互规格 2026-08-16：展示 ≠ 抢焦点）
  enum class BottomTab { Output = 0, Test = 1, Submit = 2, Log = 3, Debug = 4 };
  enum class Panel { Problems, Detail, Bottom };
  enum class FocusPolicy {
    KeepEditor,  // 仅展示目标页，不抢走编辑器键盘焦点
    FocusPanel   // 用户主动切页时，把焦点交给底栏当前页
  };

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
  alg::DebugPanel* debugPanel() const;

  // PanelCoordinator 薄入口：切底栏 Tab + 焦点策略
  void activateBottomTab(BottomTab tab, FocusPolicy policy = FocusPolicy::KeepEditor);
  void focusEditor();

  // 布局采用版本化 JSON + Base64 持久化，拒绝损坏或不兼容的状态。
  QString layoutState() const;
  bool restoreLayoutState(const QString& state);
  void setPanelVisible(Panel panel, bool visible);
  bool isPanelVisible(Panel panel) const;

 public slots:
  void setSessionStatus(const QString& username, const QString& avatarUrl = QString(),
                        const QString& userSlug = QString());
  void setSessionOffline(const QString& username, const QString& avatarUrl = QString(),
                         const QString& userSlug = QString());
  void setManualModeBanner(bool visible);
  void setStatusBusy(bool busy);
  void setToolchainStatus(const QString& text);
  void setToolchainName(const QString& name);
  void setNetworkStatus(const QString& text);
  void setNetworkErrorActive(bool active);
  void setDebugAvailable(bool available);
  void setDebugState(alg::DebugState state);
  void setProblemSelected(bool selected);
  // 全局主题已由调用方 applyApplicationTheme；同步菜单勾选并刷新各面板（含 QML）。
  void onThemeApplied();

 signals:
  void loginRequested();
  void logoutRequested();
  void profileRequested();
  void networkRetryRequested();
  void runRequested(const QString& customInput);
  void testRequested();
  // 仅编译不运行（FR-07 Build 动作，与 F6 Build&Run 区分）
  void compileRequested();
  void debugRequested();
  void settingsRequested();
  void openLogsRequested();
  void openWorkspaceRequested();
  void aboutRequested();
  // 主题切换（视图菜单）；组合根负责持久化到 SettingsService
  void themeChanged(int mode);
  // 提交请求；参数 = 是否先跑本地测试（PRD 8.6 默认开启，可跳过）
  void submitRequested(bool runLocalTestFirst);
  // 组合根对 layoutChanged 去抖保存，关闭时立即同步落库。
  void layoutChanged();
  void layoutSaveRequested();

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override;
  void closeEvent(QCloseEvent* event) override;
  void resizeEvent(QResizeEvent* event) override;
  void moveEvent(QMoveEvent* event) override;

 private:
  void buildUi();
  void buildMenuAndShortcuts();
  void updateAccountButtonIcon(bool networkError);
  void refreshAccountChip();
  void loadAccountAvatar(const QString& url);
  QPixmap makeCircularAvatar(int size) const;
  void cycleBottomTab(int delta);
  void focusCurrentBottomPanel();
  bool isFocusInBottomPanel() const;
  void syncThemeMenu();
  void refreshThemedWidgets();
  void refreshManualModeBanner();
  void refreshToolbarIcons();
  void updateActionEnablement();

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
  alg::DebugPanel* debugPanel_ = nullptr;
  QSplitter* topSplitter_ = nullptr;
  QSplitter* verticalSplitter_ = nullptr;
  QTabWidget* bottomTabs_ = nullptr;
  bool suppressBottomFocusOnTabChange_ = false;
  QAction* loginAction_ = nullptr;
  QAction* logoutAction_ = nullptr;
  QAction* profileAction_ = nullptr;
  QAction* retryNetworkAction_ = nullptr;
  QAction* runAction_ = nullptr;
  QAction* testAction_ = nullptr;
  QAction* compileAction_ = nullptr;
  QAction* submitAction_ = nullptr;
  QAction* debugAction_ = nullptr;
  QAction* debugStopAction_ = nullptr;
  QAction* stepOverAction_ = nullptr;
  QAction* stepIntoAction_ = nullptr;
  QAction* stepOutAction_ = nullptr;
  QAction* openWorkspaceAction_ = nullptr;
  QAction* darkThemeAction_ = nullptr;
  QAction* lightThemeAction_ = nullptr;
  QAction* toggleProblemsPanelAction_ = nullptr;
  QAction* toggleDetailPanelAction_ = nullptr;
  QAction* toggleBottomPanelAction_ = nullptr;
  QAction* undoAction_ = nullptr;
  QAction* redoAction_ = nullptr;
  QAction* saveAction_ = nullptr;
  QAction* findAction_ = nullptr;
  QAction* replaceAction_ = nullptr;
  QLabel* manualModeBanner_ = nullptr;
  QWidget* accountChip_ = nullptr;
  QLabel* accountToolbarAvatar_ = nullptr;
  QMenu* accountMenu_ = nullptr;
  QLabel* accountMenuNameLabel_ = nullptr;
  QLabel* accountMenuHintLabel_ = nullptr;
  QLabel* accountMenuAvatarLabel_ = nullptr;
  QNetworkAccessManager* avatarNam_ = nullptr;
  QNetworkReply* avatarReply_ = nullptr;
  QString accountAvatarUrl_;
  QString accountUserSlug_;
  QPixmap accountAvatar_;
  bool accountOffline_ = false;
  bool accountNetworkError_ = false;
  bool restoringLayout_ = false;
  bool hasProblem_ = false;
  bool loggedIn_ = false;
  bool busy_ = false;
  bool debugAvailable_ = false;
  alg::DebugState debugState_ = alg::DebugState::Idle;
};
