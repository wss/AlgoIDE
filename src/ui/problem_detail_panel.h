#pragma once

#include <QWidget>

#include "common/problem.h"

class QLabel;
class QTextBrowser;

// 题目详情面板（TDD 7.1 右侧）：题号/难度/标题头部 + 描述 + 示例 + 代码模板。
// 数据经 showDetail() 注入（演示阶段由 MainWindow 直接调用；
// ProblemService 落地后由 detailReady 信号连接，见 TDD 6.12.3）。
namespace alg {

class ProblemDetailPanel : public QWidget {
  Q_OBJECT
 public:
  explicit ProblemDetailPanel(QWidget* parent = nullptr);

  void showDetail(const ProblemDetail& detail);
  void showEmpty();
  // 审计 M16：主题切换时重渲染 HTML（颜色取自 theme_palette，随主题变化）
  void refreshTheme();

 private:
  void renderHtml(const ProblemDetail& detail);

  QLabel* titleLabel_ = nullptr;
  QLabel* difficultyLabel_ = nullptr;
  QTextBrowser* browser_ = nullptr;
  ProblemDetail lastDetail_;
  bool hasDetail_ = false;
};

}  // namespace alg
