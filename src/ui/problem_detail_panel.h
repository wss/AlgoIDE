#pragma once

#include <QWidget>

#include "common/problem.h"

class QQuickWidget;

// 题目详情面板（TDD 7.1 右侧）：QML View + C++ ProblemDetailModel。
// 对外 API 不变：showDetail / showEmpty / refreshTheme（Application 仍按信号注入）。
namespace alg {

class ProblemDetailModel;
class QmlTheme;

class ProblemDetailPanel : public QWidget {
  Q_OBJECT
 public:
  explicit ProblemDetailPanel(QWidget* parent = nullptr);
  ~ProblemDetailPanel() override;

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
  void setupQuickView();

  QQuickWidget* quickView_ = nullptr;
  ProblemDetailModel* detailModel_ = nullptr;
  QmlTheme* qmlTheme_ = nullptr;
};

}  // namespace alg
