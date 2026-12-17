#include "infra/process_engine.h"

#include <QProcess>
#include <QPromise>
#include <QProcessEnvironment>
#include <QDir>
#include <QTimer>

#include <atomic>
#include <mutex>
#include <utility>

#include "infra/log_service.h"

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
  if (!runtimePath_.isEmpty()) {
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("PATH"),
                       runtimePath_ + QDir::listSeparator() +
                           environment.value(QStringLiteral("PATH")));
    process->setProcessEnvironment(environment);
  }
  if (!request.workingDirectory.isEmpty()) process->setWorkingDirectory(request.workingDirectory);
  state->timer.start();

#ifdef Q_OS_WIN
  state->jobHandle = CreateJobObjectW(nullptr, nullptr);
  if (state->jobHandle) {
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION jobInfo{};
    jobInfo.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    // 审计 M14：检查 SetInformationJobObject 返回值，失败时记录告警
    if (!SetInformationJobObject(static_cast<HANDLE>(state->jobHandle),
                                 JobObjectExtendedLimitInformation, &jobInfo, sizeof(jobInfo))) {
      LOG_WARN("process engine: SetInformationJobObject failed (err={})", GetLastError());
    }
    process->setCreateProcessArgumentsModifier([state](QProcess::CreateProcessArguments* args) {
      if (!state->jobHandle || !args->processInformation->hProcess) return;
      state->pid = static_cast<qint64>(args->processInformation->dwProcessId);
      // 审计 M14：入 job 失败（如宿主已在不允许嵌套的 Job 中）→ 记录并启用 taskkill 兜底
      state->jobAssigned =
          AssignProcessToJobObject(static_cast<HANDLE>(state->jobHandle),
                                   args->processInformation->hProcess) != 0;
      if (!state->jobAssigned)
        LOG_WARN("process engine: AssignProcessToJobObject failed (err={}), 将使用 taskkill 兜底",
                 GetLastError());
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
    if (state->jobHandle && state->jobAssigned) {
      TerminateJobObject(static_cast<HANDLE>(state->jobHandle), 1);
    } else if (state->pid > 0) {
      // 审计 M14：入 job 失败时的兜底——taskkill 整树终止（/T），不等待超过 5s
      QProcess* killer = new QProcess(process);
      killer->setProgram(QStringLiteral("taskkill"));
      killer->setArguments({QStringLiteral("/PID"), QString::number(state->pid),
                            QStringLiteral("/T"), QStringLiteral("/F")});
      QObject::connect(killer, &QProcess::finished, killer, &QObject::deleteLater);
      killer->start();
      QTimer::singleShot(5000, killer, [killer]() {
        if (killer->state() != QProcess::NotRunning) killer->kill();
      });
      LOG_WARN("process engine: job 分配失败，已用 taskkill /T /F 终止进程树 pid={}",
               state->pid);
    }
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
