#pragma once

#include <QWidget>

#include "common/problem.h"

class QLineEdit;
class QComboBox;
class QLabel;
class QListView;
class QPushButton;

namespace alg {

class ProblemListModel;
class ProblemFilterModel;

// 题目面板（TDD 7.1 / 6.12.5）：搜索框 + 难度筛选 + 标签筛选 + 题目列表。
// 数据流：ProblemService::listReady → setProblems() → Model → Proxy → QListView，
// View 点击经 problemSelected(titleSlug) 信号对外暴露。
class ProblemsPanel : public QWidget {
  Q_OBJECT
 public:
  explicit ProblemsPanel(QWidget* parent = nullptr);

  void setProblems(QVector<Problem> problems);
  void setKeyword(const QString& keyword);
  void setDifficultyFilter(const QString& difficulty);  // easy/medium/hard/空
  int visibleCount() const;

 public slots:
  // M8：拉取进度提示（total<0 时仅显示已拉取数）；listReady 时经 setProblems 隐藏。
  void showListProgress(int fetched, int total);

 signals:
  void problemSelected(const QString& titleSlug);
  // 手动刷新题库列表（PRD 8.1 获取题目；登录成功后也会自动刷新）。
  // force=true 表示强制重拉（跳过缓存新鲜度短路，H3）。
  void refreshRequested(bool force);

 private:
  void onDifficultyChanged(int index);

  QLineEdit* searchEdit_ = nullptr;
  QLineEdit* tagEdit_ = nullptr;  // 标签筛选（M15）
  QComboBox* difficultyBox_ = nullptr;
  QLabel* progressLabel_ = nullptr;
  QListView* listView_ = nullptr;
  QPushButton* refreshButton_ = nullptr;
  ProblemListModel* listModel_ = nullptr;
  ProblemFilterModel* filterModel_ = nullptr;
};

}  // namespace alg
