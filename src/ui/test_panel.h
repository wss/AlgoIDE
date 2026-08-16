#pragma once

#include <QWidget>

#include "common/test_case.h"
#include "core/test_engine.h"

class QLabel;
class QListView;
class QPlainTextEdit;
class QPushButton;

namespace alg {

class CaseListModel;

// 测试面板：左用例列表（色点状态）+ 右选中详情（输入/期望/实际）。
// 用例 CRUD 只发信号，由 Application 经 WorkspaceManager 落盘后 setCases 回灌。
class TestPanel : public QWidget {
  Q_OBJECT

 public:
  explicit TestPanel(QWidget* parent = nullptr);

  void setResults(QVector<TestResult> results);
  void setCases(QVector<TestCase> cases);
  void setCaseCount(int count);
  // 主路径进行中文案（P1）：编译中 / 测试中…
  void showProgress(const QString& text);
  int passedCount() const;
  void refreshTheme();

 signals:
  void testRequested();
  void caseSaveRequested(const alg::TestCase& c);
  void caseDeleteRequested(const QString& file);
  void caseToggleRequested(const QString& file, bool enabled);

 private:
  TestCase selectedCase() const;
  void openEditDialog(const TestCase* preset);
  void updateDetail();
  void applySummaryStyle();
  void applyDetailChrome();

  QPushButton* runButton_ = nullptr;
  QPushButton* addButton_ = nullptr;
  QPushButton* editButton_ = nullptr;
  QPushButton* deleteButton_ = nullptr;
  QPushButton* toggleButton_ = nullptr;
  QLabel* summaryLabel_ = nullptr;
  QListView* caseList_ = nullptr;
  QLabel* detailStatus_ = nullptr;
  QLabel* inputLabel_ = nullptr;
  QLabel* expectedLabel_ = nullptr;
  QLabel* actualLabel_ = nullptr;
  QPlainTextEdit* inputView_ = nullptr;
  QPlainTextEdit* expectedView_ = nullptr;
  QPlainTextEdit* actualView_ = nullptr;
  CaseListModel* caseModel_ = nullptr;

  bool hasResults_ = false;
  bool lastHadTimeout_ = false;
  bool lastHadCrash_ = false;
};

}  // namespace alg
