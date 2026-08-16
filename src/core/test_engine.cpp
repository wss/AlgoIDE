#include "core/test_engine.h"

#include <QRegularExpression>
#include <QStringList>

#include <utility>

namespace alg {

TestEngine::TestEngine(QObject* parent) : QObject(parent) {}

void TestEngine::runAll(const RunResult& run, const QVector<QString>& expectedOutputs,
                        const QVector<QString>& caseIds) {
  QVector<TestResult> results;
  const QVector<QString> actualCases = splitCases(run.stdoutData);
  const int count = qMax(actualCases.size(), expectedOutputs.size());
  results.reserve(count + 1);
  for (int i = 0; i < count; ++i) {
    TestResult result;
    result.caseIndex = i;
    result.caseId = i < caseIds.size() ? caseIds.at(i) : QString();
    result.expected = i < expectedOutputs.size() ? expectedOutputs.at(i) : QString();
    result.actual = i < actualCases.size() ? actualCases.at(i) : QString();
    result.passed = linesEqual(result.expected, result.actual);
    // 审计 H7：运行元信息回填，超时/崩溃显性化。
    // 崩溃判定：exitCode > 0（-1 = 未启动哨兵值，不视为崩溃）。
    result.durationMs = run.durationMs;
    result.exitCode = run.exitCode;
    result.timedOut = run.timedOut;
    result.crashed = !run.timedOut && run.exitCode > 0;
    if (result.timedOut) result.passed = false;
    results.push_back(std::move(result));
  }
  // 审计 H7：程序超时/崩溃/无输出时也要有一条汇总结果，UI 可展示原因
  if (run.timedOut || run.exitCode > 0 || results.isEmpty()) {
    TestResult summary;
    summary.caseIndex = -1;
    summary.durationMs = run.durationMs;
    summary.exitCode = run.exitCode;
    summary.timedOut = run.timedOut;
    summary.crashed = !run.timedOut && run.exitCode > 0;
    summary.passed = false;
    results.push_back(std::move(summary));
  }
  emit finished(results);
}

QVector<QString> TestEngine::splitCases(const QByteArray& stdoutData) {
  QVector<QString> cases;
  const QString text = QString::fromUtf8(stdoutData).replace("\r\n", "\n");
  const QRegularExpression markerRe(QStringLiteral(R"(---CASE (\d+)---)"));
  QRegularExpressionMatchIterator it = markerRe.globalMatch(text);
  int lastEnd = -1;
  while (it.hasNext()) {
    const QRegularExpressionMatch match = it.next();
    if (lastEnd >= 0) cases << text.mid(lastEnd, match.capturedStart() - lastEnd).trimmed();
    lastEnd = match.capturedEnd();
  }
  if (lastEnd >= 0) cases << text.mid(lastEnd).trimmed();
  return cases;
}

bool TestEngine::linesEqual(const QString& expected, const QString& actual) {
  const QStringList expectedLines = expected.split('\n');
  const QStringList actualLines = actual.split('\n');
  if (expectedLines.size() != actualLines.size()) return false;
  for (int i = 0; i < expectedLines.size(); ++i) {
    if (expectedLines.at(i).trimmed() != actualLines.at(i).trimmed()) return false;
  }
  return true;
}

}  // namespace alg
