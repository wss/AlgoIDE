#pragma once

#include <QWidget>
#include <QStringList>

#include "common/problem.h"

class QQuickWidget;

namespace alg {

class ProblemListModel;
class ProblemFilterModel;
class ProblemListBridge;
class QmlTheme;

// 题目面板：整页 QML（标题/筛选/列表）；数据经 Model/Bridge。
class ProblemsPanel : public QWidget {
  Q_OBJECT
 public:
  explicit ProblemsPanel(QWidget* parent = nullptr);
  ~ProblemsPanel() override;

  void setProblems(QVector<Problem> problems);
  void setKeyword(const QString& keyword);
  void setDifficultyFilter(const QString& difficulty);
  void setTagFilter(const QString& tagKey);
  int visibleCount() const;
  void refreshTheme();

 public slots:
  void showListProgress(int fetched, int total);

 signals:
  void problemSelected(const QString& titleSlug);
  void refreshRequested(bool force);

 private:
  void onDifficultyIndex(int index);
  void setupQuickList();
  void rebuildAvailableTags();

  QQuickWidget* quickList_ = nullptr;
  ProblemListModel* listModel_ = nullptr;
  ProblemFilterModel* filterModel_ = nullptr;
  ProblemListBridge* listBridge_ = nullptr;
  QmlTheme* qmlTheme_ = nullptr;
  QStringList availableTagKeys_;
};

}  // namespace alg
