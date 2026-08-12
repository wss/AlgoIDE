#pragma once

#include <QMainWindow>

class QAction;
class QLabel;

namespace alg {
class ProblemsPanel;
class ProblemDetailPanel;
class SessionDialog;
class ErrorBanner;
}  // namespace alg

// 主窗口（TDD 7.1）：布局 = QSplitter[ ProblemsPanel | ProblemDetailPanel ]。
// 数据由 Application 经信号注入（TDD 6.12.3），本类不直接持有核心服务。
class MainWindow : public QMainWindow {
  Q_OBJECT

 public:
  explicit MainWindow(QWidget* parent = nullptr);

  alg::ProblemsPanel* problemsPanel() const;
  alg::ProblemDetailPanel* detailPanel() const;
  alg::SessionDialog* sessionDialog() const;
  alg::ErrorBanner* errorBanner() const;

 public slots:
  void setSessionStatus(const QString& username);

 signals:
  void loginRequested();
  void logoutRequested();

 private:
  void buildUi();

  alg::ProblemsPanel* problemsPanel_ = nullptr;
  alg::ProblemDetailPanel* detailPanel_ = nullptr;
  alg::SessionDialog* sessionDialog_ = nullptr;
  alg::ErrorBanner* errorBanner_ = nullptr;
  QLabel* sessionStatusLabel_ = nullptr;
  QAction* loginAction_ = nullptr;
  QAction* logoutAction_ = nullptr;
};
