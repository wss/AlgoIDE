#pragma once

#include <QObject>
#include <QString>
#include <QVector>

#include "core/runner_engine.h"

namespace alg {

// 单条用例比对结果（TDD 6.8）：UI 显示 Pass/Fail、期望/实际输出；
// V1.8 增补运行元信息（审计 H7）：耗时/退出码/超时/崩溃显性化，不再一律判 Fail。
struct TestResult {
  int caseIndex = -1;
  QString caseId;  // 用例文件名（case_001 等；空 = 无对应文件，回退用序号展示）
  bool passed = false;
  QString expected;
  QString actual;
  int exitCode = 0;
  double durationMs = 0;
  bool timedOut = false;   // 程序超时（PRD 8.5：超时显性提示，不混同为普通失败）
  bool crashed = false;    // 未超时但非零退出（异常退出）
};

// 测试引擎（TDD 6.8 / 6.12.2 core/test_engine）：
// 解析 ---CASE n--- 标记切分运行输出，与期望输出按行比较（忽略行首尾空白）。
// V0.1 全部用例结果完整展示，比对规则后续提供精确比较选项。
// caseIds 与 expectedOutputs 同序（仅含启用用例），用于把结果映射回用例编号。
class TestEngine : public QObject {
  Q_OBJECT

 public:
  explicit TestEngine(QObject* parent = nullptr);

  void runAll(const RunResult& run, const QVector<QString>& expectedOutputs,
              const QVector<QString>& caseIds = {});

 signals:
  void finished(QVector<alg::TestResult> results);

 private:
  static QVector<QString> splitCases(const QByteArray& stdoutData);
  static bool linesEqual(const QString& expected, const QString& actual);
};

}  // namespace alg
