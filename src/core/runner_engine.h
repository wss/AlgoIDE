#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>

namespace alg {

class ProcessEngine;

// 运行模式（TDD 6.7）：Run 输入框有内容 → 单用例；Run 空输入 / Test → 批量。
enum class RunMode { Run, Test };

// 运行结果（PRD / TDD 6.7）
struct RunResult {
  bool success = false;
  QByteArray stdoutData;
  QByteArray stderrData;
  int exitCode = -1;
  double durationMs = 0;
  bool timedOut = false;
  QString error;
};

// 运行引擎（TDD 6.7 / 6.12.2 core/runner_engine）：
// 编译成功后启动 main.exe；参数分发：
// - Run + 输入框非空 + 非 Manual → 附加 --case，stdin 送入单用例；
// - Test / Run 空输入 → 无参数（批量，跑全部用例）；
// - Manual Mode → 不解释 --case，stdin 原样透传。
// stdin 管道始终接入；默认整体超时 15s，超时后 timedOut=true。
class RunnerEngine : public QObject {
  Q_OBJECT

 public:
  explicit RunnerEngine(ProcessEngine* process, QObject* parent = nullptr);

  void run(const QString& programPath, const QString& workingDirectory, const QByteArray& stdinData,
           RunMode mode, bool manualMode, int timeoutMs = -1, const QStringList& extraArgs = {});

  // 运行超时（毫秒）；设置页可调（TDD 6.11），-1 表示用默认 15s
  void setTimeoutMs(int ms) { timeoutMs_ = ms; }
  int timeoutMs() const { return timeoutMs_; }

  // 参数分发规则（TDD 6.7）：Run + 输入非空 + 非 Manual → --case；其余为空。
  static QStringList dispatchArgs(const QByteArray& stdinData, RunMode mode, bool manualMode);

 signals:
  void runFinished(alg::RunResult result);

 private:
  ProcessEngine* process_ = nullptr;
  int timeoutMs_ = 15000;  // 审计 H6/F7：集中为具名成员，设置页可调
};

}  // namespace alg
