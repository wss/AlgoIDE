#pragma once

#include <QStringList>
#include <QWidget>

#include "common/problem.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QListView;
class QPushButton;
class QStackedWidget;

namespace alg {

class ProblemListModel;
class ProblemFilterModel;

// 首帧题库使用原生 Widgets；数据仍经 Model → Proxy → QListView。
// 只有按需打开的辅助面板使用 QML，避免主窗口创建首套 Quick 渲染资源（AC-08）。
class ProblemsPanel : public QWidget {
  Q_OBJECT
 public:
  explicit ProblemsPanel(QWidget* parent = nullptr);
  ~ProblemsPanel() override = default;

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

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  void onDifficultyIndex(int index);
  void rebuildAvailableTags();
  void clearFilters();
  void updateEmptyState();
  void activate(const QModelIndex& index);

  QLineEdit* searchEdit_ = nullptr;
  QComboBox* difficultyBox_ = nullptr;
  QComboBox* tagBox_ = nullptr;
  QLabel* progressLabel_ = nullptr;
  QListView* listView_ = nullptr;
  QStackedWidget* contentStack_ = nullptr;
  QPushButton* refreshButton_ = nullptr;
  ProblemListModel* listModel_ = nullptr;
  ProblemFilterModel* filterModel_ = nullptr;
  QStringList availableTagKeys_{QString()};
};

}  // namespace alg
