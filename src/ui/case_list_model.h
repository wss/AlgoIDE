#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QVector>

#include "common/test_case.h"
#include "core/test_engine.h"

namespace alg {

// 用例列表模型（TDD 6.12.5 MVD / PRD 8.5）：行 = 一个本地测试用例。
// 左侧色点语义：绿通过 / 红失败 / 黄需注意 / 灰未跑或停用。
class CaseListModel : public QAbstractListModel {
  Q_OBJECT

 public:
  enum Roles {
    FileRole = Qt::UserRole + 1,
    InputRole,
    ExpectedRole,
    EnabledRole,
    SourceRole,
    RunStatusRole,  // RunStatus as int
    ActualRole,     // 跑测实际输出（无结果为空）
  };

  enum class RunStatus {
    NotRun = 0,   // 灰：尚未运行
    Passed,       // 绿
    Failed,       // 红
    Warning,      // 黄：期望空 / 超时 / 崩溃
    Disabled,     // 灰：已停用
  };

  explicit CaseListModel(QObject* parent = nullptr);

  void setCases(QVector<TestCase> cases);
  void clear();
  // 按 caseId(=file) 写入跑测结果；无匹配项保持 NotRun
  void setResults(const QVector<TestResult>& results);
  void clearResults();

  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
  QHash<int, QByteArray> roleNames() const override;

  const TestCase& caseAt(int row) const;
  TestResult resultForFile(const QString& file) const;
  bool hasResultForFile(const QString& file) const;
  QVector<TestCase> cases() const { return cases_; }
  int passedCount() const;
  void refreshVisuals();  // 主题切换后重绘色点

 private:
  RunStatus statusAt(int row) const;
  static QPixmap statusDot(RunStatus status);

  QVector<TestCase> cases_;
  QHash<QString, TestResult> resultsByFile_;
};

}  // namespace alg
