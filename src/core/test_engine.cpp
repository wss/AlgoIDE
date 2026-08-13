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
  results.reserve(count);
  for (int i = 0; i < count; ++i) {
    TestResult result;
    result.caseIndex = i;
    result.caseId = i < caseIds.size() ? caseIds.at(i) : QString();
    result.expected = i < expectedOutputs.size() ? expectedOutputs.at(i) : QString();
    result.actual = i < actualCases.size() ? actualCases.at(i) : QString();
    result.passed = linesEqual(result.expected, result.actual);
    results.push_back(std::move(result));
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
