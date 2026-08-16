#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QVector>

#include "core/compile_error.h"

namespace alg {

class ToolchainManager;
class ProcessEngine;
class TaskExecutor;

// 编译结果（TDD 6.6）：退出码、原始输出与解析后的错误条目。
struct BuildResult {
  bool success = false;
  int exitCode = -1;
  double durationMs = 0;
  QByteArray stdoutData;
  QByteArray stderrData;
  QVector<CompileErrorItem> errors;
  QString error;  // 非编译失败（工具链缺失/超时/启动失败）时的说明
};

// 编译服务（TDD 6.6 / 6.12.2 core/compiler_service）：
// g++ 全量编译 solution.cpp + main.cpp → build/main.exe；
// 经 -include algoide_stl.h 注入常用 STL（不改写题面代码）；
// 错误解析在 TaskExecutor 后台执行，结果经 compileFinished 回 UI 线程。
// V0.1 不做增量编译。
class CompilerService : public QObject {
  Q_OBJECT

 public:
  CompilerService(ToolchainManager* toolchain, ProcessEngine* process, TaskExecutor* executor,
                  QObject* parent = nullptr);

  void build(const QString& workspaceDir, const QString& compilerStd = QStringLiteral("c++17"),
             const QString& compilerFlags = QStringLiteral("-O2 -pipe -Wall"),
             const QString& outputRelPath = QStringLiteral("build/main.exe"));

  // 编译超时（毫秒）；设置页可调（TDD 6.11），默认 120s
  void setTimeoutMs(int ms) { timeoutMs_ = ms; }
  int timeoutMs() const { return timeoutMs_; }

 signals:
  void compileFinished(alg::BuildResult result);

 private:
  static QVector<CompileErrorItem> parseErrors(const QByteArray& stderrData);

  ToolchainManager* toolchain_ = nullptr;
  ProcessEngine* process_ = nullptr;
  TaskExecutor* executor_ = nullptr;
  int timeoutMs_ = 120000;
};

}  // namespace alg
