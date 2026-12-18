#pragma once

#include <QWidget>

#include "common/problem.h"

class QLabel;
class QTextBrowser;

namespace alg {

class ProblemDetailModel;

// 原生题面：标题/标签 + 安全 HTML + 示例输入输出与示例动作。
// 对外 API 与 QML 版本一致，Application 不需要改变接线。
class ProblemDetailPanel : public QWidget {
  Q_OBJECT
 public:
  explicit ProblemDetailPanel(QWidget* parent = nullptr);
  ~ProblemDetailPanel() override = default;

  void showDetail(const ProblemDetail& detail);
  void showEmpty();
  void refreshTheme();
  static bool isSafeExternalLink(const QString& link);
  Q_INVOKABLE void openExternalLink(const QString& link);
  Q_INVOKABLE void copyExampleInput(int index);
  Q_INVOKABLE void fillExampleInput(int index);
  Q_INVOKABLE void addExampleCase(int index);

 signals:
  void exampleFillRequested(int index);
  void exampleCaseRequested(const alg::ProblemExample& example);

 private:
  void render();

  QLabel* titleLabel_ = nullptr;
  QLabel* difficultyLabel_ = nullptr;
  QLabel* tagsLabel_ = nullptr;
  QLabel* emptyHint_ = nullptr;
  QTextBrowser* browser_ = nullptr;
  ProblemDetailModel* detailModel_ = nullptr;
};

}  // namespace alg
