#pragma once

#include <QWidget>

#include "common/problem.h"

class QLineEdit;
class QComboBox;
class QListView;
class QPushButton;

namespace alg {

class ProblemListModel;
class ProblemFilterModel;

// 题目面板（TDD 7.1 / 6.12.5）：搜索框 + 难度筛选 + 题目列表。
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

 signals:
  void problemSelected(const QString& titleSlug);
  // 手动刷新题库列表（PRD 8.1 获取题目；登录成功后也会自动刷新）
  void refreshRequested();

 private:
  void onDifficultyChanged(int index);

  QLineEdit* searchEdit_ = nullptr;
  QComboBox* difficultyBox_ = nullptr;
  QListView* listView_ = nullptr;
  QPushButton* refreshButton_ = nullptr;
  ProblemListModel* listModel_ = nullptr;
  ProblemFilterModel* filterModel_ = nullptr;
};

}  // namespace alg
