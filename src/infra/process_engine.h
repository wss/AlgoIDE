#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QFuture>
#include <QObject>
#include <QString>
#include <QStringList>

#include <memory>

namespace alg {

// 进程请求（TDD 6.7 infra/process_engine）：程序、参数、工作目录、stdin、超时。
struct ProcessRequest {
  QString programPath;
  QString workingDirectory;
  QStringList args;
  QByteArray stdinData;
  int timeoutMs = 15000;
};

struct ProcessResult {
  int exitCode = -1;
  QByteArray stdoutData;
  QByteArray stderrData;
  double durationMs = 0;
  bool started = false;
  bool timedOut = false;
  QString error;
};

// 进程引擎（TDD 6.7 infra/process_engine）：封装 QProcess 的 start/stop/kill、
// stdin/stdout/stderr、超时与退出码。Windows 下通过 Job Object
// （KILL_ON_JOB_CLOSE + TerminateJobObject）整树终止，避免子进程逃逸。
// 全部异步返回 QFuture；超时后 kill 并返回 timedOut=true。
class ProcessEngine : public QObject {
  Q_OBJECT

 public:
  explicit ProcessEngine(QObject* parent = nullptr);

  QFuture<ProcessResult> run(const ProcessRequest& request);

  // 仅为编译、运行等子进程前置当前工具链的 DLL 搜索目录；不修改系统 PATH。
  // 空字符串恢复为仅继承应用环境，重选工具链时必须同步更新。
  void setRuntimePath(const QString& path) { runtimePath_ = path; }

 private:
  QString runtimePath_;
  struct RunState {
    QByteArray stdoutBuffer;
    QByteArray stderrBuffer;
    bool timedOut = false;
    QElapsedTimer timer;
#ifdef Q_OS_WIN
    void* jobHandle = nullptr;
    bool jobAssigned = false;  // 审计 M14：入 job 失败时用 taskkill 兜底
    qint64 pid = 0;
#endif
  };
};

}  // namespace alg
