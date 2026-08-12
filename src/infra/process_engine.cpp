#include "infra/process_engine.h"

#include <QProcess>
#include <QPromise>
#include <QTimer>

#include <atomic>
#include <mutex>
#include <utility>

#ifdef Q_OS_WIN
// clang-format off
#include <windows.h>
// clang-format on
#endif

namespace alg {

ProcessEngine::ProcessEngine(QObject* parent) : QObject(parent) {}

QFuture<ProcessResult> ProcessEngine::run(const ProcessRequest& request) {
  auto promise = std::make_shared<QPromise<ProcessResult>>();
  QFuture<ProcessResult> future = promise->future();
  auto once = std::make_shared<std::once_flag>();
  auto state = std::make_shared<RunState>();

  auto* process = new QProcess(this);
  process->setProcessChannelMode(QProcess::SeparateChannels);
  if (!request.workingDirectory.isEmpty()) process->setWorkingDirectory(request.workingDirectory);
  state->timer.start();

#ifdef Q_OS_WIN
  state->jobHandle = CreateJobObjectW(nullptr, nullptr);
  if (state->jobHandle) {
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION jobInfo{};
    jobInfo.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(static_cast<HANDLE>(state->jobHandle),
                            JobObjectExtendedLimitInformation, &jobInfo, sizeof(jobInfo));
    process->setCreateProcessArgumentsModifier([state](QProcess::CreateProcessArguments* args) {
      if (state->jobHandle && args->processInformation->hProcess) {
        AssignProcessToJobObject(static_cast<HANDLE>(state->jobHandle),
                                 args->processInformation->hProcess);
      }
    });
  }
#endif

  auto resolve = [promise, once, state](ProcessResult result) {
    std::call_once(*once, [&]() {
#ifdef Q_OS_WIN
      if (state->jobHandle) {
        CloseHandle(static_cast<HANDLE>(state->jobHandle));
        state->jobHandle = nullptr;
      }
#endif
      result.durationMs = state->timer.nsecsElapsed() / 1e6;
      promise->addResult(result);
      promise->finish();
    });
  };

  QObject::connect(process, &QProcess::readyReadStandardOutput, process,
                   [process, state]() { state->stdoutBuffer += process->readAllStandardOutput(); });
  QObject::connect(process, &QProcess::readyReadStandardError, process,
                   [process, state]() { state->stderrBuffer += process->readAllStandardError(); });
  QObject::connect(process, &QProcess::started, process, [process, request]() {
    process->write(request.stdinData);
    process->closeWriteChannel();  // stdin 始终接入（EOF 闭合）
  });
  QObject::connect(process, &QProcess::finished, process,
                   [process, state, resolve](int exitCode, QProcess::ExitStatus) {
                     ProcessResult r;
                     r.exitCode = exitCode;
                     r.started = true;
                     r.timedOut = state->timedOut;
                     r.stdoutData = state->stdoutBuffer;
                     r.stderrData = state->stderrBuffer;
                     process->deleteLater();
                     resolve(std::move(r));
                   });
  QObject::connect(process, &QProcess::errorOccurred, process,
                   [process, resolve](QProcess::ProcessError error) {
                     if (error != QProcess::FailedToStart) return;
                     ProcessResult r;
                     r.started = false;
                     r.error = process->errorString();
                     process->deleteLater();
                     resolve(std::move(r));
                   });

  auto* timer = new QTimer(process);
  timer->setSingleShot(true);
  QObject::connect(timer, &QTimer::timeout, process, [process, state, resolve]() {
    if (state->timedOut) return;
    state->timedOut = true;
#ifdef Q_OS_WIN
    if (state->jobHandle) TerminateJobObject(static_cast<HANDLE>(state->jobHandle), 1);
#endif
    process->kill();  // 触发 finished → 以 timedOut 结算
    // 兜底：极端情况下 finished 未触发时直接结算（once_flag 保证只结算一次）。
    QTimer::singleShot(2000, process, [state, resolve]() {
      ProcessResult r;
      r.started = true;
      r.timedOut = state->timedOut;
      r.error = QStringLiteral("进程未退出，强制结束");
      resolve(std::move(r));
    });
  });

  timer->start(request.timeoutMs);
  process->start(request.programPath, request.args);
  return future;
}

}  // namespace alg
