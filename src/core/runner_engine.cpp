#include "core/runner_engine.h"

#include <QFutureWatcher>

#include "infra/process_engine.h"

namespace alg {

RunnerEngine::RunnerEngine(ProcessEngine* process, QObject* parent)
    : QObject(parent), process_(process) {}

void RunnerEngine::run(const QString& programPath, const QString& workingDirectory,
                       const QByteArray& stdinData, RunMode mode, bool manualMode, int timeoutMs,
                       const QStringList& extraArgs) {
  RunResult failed;
  failed.error = QStringLiteral("运行引擎未装配");
  if (!process_ || programPath.isEmpty()) {
    emit runFinished(failed);
    return;
  }

  ProcessRequest request;
  request.programPath = programPath;
  request.workingDirectory = workingDirectory;
  request.stdinData = stdinData;
  request.timeoutMs = timeoutMs > 0 ? timeoutMs : timeoutMs_;  // -1 → 默认/设置值
  request.args = dispatchArgs(stdinData, mode, manualMode) + extraArgs;

  auto* watcher = new QFutureWatcher<ProcessResult>(this);
  QObject::connect(watcher, &QFutureWatcher<ProcessResult>::finished, this, [this, watcher]() {
    const ProcessResult pr = watcher->result();
    watcher->deleteLater();
    RunResult result;
    result.stdoutData = pr.stdoutData;
    result.stderrData = pr.stderrData;
    result.exitCode = pr.exitCode;
    result.timedOut = pr.timedOut;
    result.durationMs = pr.durationMs;
    result.error = pr.error;
    result.success = pr.started && pr.exitCode == 0 && !pr.timedOut;
    emit runFinished(result);
  });
  watcher->setFuture(process_->run(request));
}

QStringList RunnerEngine::dispatchArgs(const QByteArray& stdinData, RunMode mode, bool manualMode) {
  if (mode == RunMode::Run && !stdinData.isEmpty() && !manualMode)
    return {QStringLiteral("--case")};
  return {};
}

}  // namespace alg
