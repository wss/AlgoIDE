#pragma once

#include <QWidget>

#include "common/test_case.h"
#include "core/test_engine.h"

class QQuickWidget;

namespace alg {

class CaseListModel;
class QmlTheme;
class TestPanelBridge;

class TestPanel : public QWidget {
  Q_OBJECT

 public:
  explicit TestPanel(QWidget* parent = nullptr);
  ~TestPanel() override;

  void setResults(QVector<TestResult> results);
  void setCases(QVector<TestCase> cases);
  void setCaseCount(int count);
  void showProgress(const QString& text);
  int passedCount() const;
  void refreshTheme();

 signals:
  void testRequested();
  void caseSaveRequested(const alg::TestCase& c);
  void caseDeleteRequested(const QString& file);
  void caseToggleRequested(const QString& file, bool enabled);

 protected:
  void showEvent(QShowEvent* event) override;

 private:
  TestCase selectedCase() const;
  void openEditDialog(const TestCase* preset);
  void updateDetail();
  void updateSelectionChrome();
  void applySummary(const QString& text, const QString& tip = {});
  void setupQuickView();

  QQuickWidget* quickView_ = nullptr;
  CaseListModel* caseModel_ = nullptr;
  TestPanelBridge* testBridge_ = nullptr;
  QmlTheme* qmlTheme_ = nullptr;

  bool hasResults_ = false;
  bool lastHadTimeout_ = false;
  bool lastHadCrash_ = false;
};

}  // namespace alg
