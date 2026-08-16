#include "core/compiler_service.h"

#include <QDir>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QRegularExpression>

#include "core/toolchain_manager.h"
#include "infra/process_engine.h"
#include "infra/task_executor.h"

namespace alg {

namespace {

#ifndef ALGOIDE_SOURCE_DIR
#error "ALGOIDE_SOURCE_DIR 未定义（CMake 注入）"
#endif

// 优先用工作区副本（选题时刷新）；缺失时回退随包源文件，保证单测/旧工作区可编。
QString resolveStlPrelude(const QString& workspaceDir) {
  const QString inWorkspace = workspaceDir + QStringLiteral("/algoide_stl.h");
  if (QFileInfo::exists(inWorkspace)) return inWorkspace;
  return QString::fromUtf8(ALGOIDE_SOURCE_DIR) + QStringLiteral("/src/resources/algoide_stl.h");
}

QVector<CompileErrorItem> parseCompileErrors(const QByteArray& stderrData) {
  QVector<CompileErrorItem> items;
  const QRegularExpression re(
      QStringLiteral(R"(^(.+?):(\d+)(?::(\d+))?:\s+(fatal error|error):\s*(.+)$)"));
  const QStringList lines = QString::fromUtf8(stderrData).replace("\r\n", "\n").split('\n');
  for (const QString& line : lines) {
    const QRegularExpressionMatch match = re.match(line);
    if (!match.hasMatch()) continue;
    CompileErrorItem item;
    item.file = match.captured(1);
    item.line = match.captured(2).toInt();
    item.column = match.captured(3).isEmpty() ? -1 : match.captured(3).toInt();
    item.message = match.captured(5);
    item.raw = line;
    items.push_back(std::move(item));
  }
  return items;
}

}  // namespace

CompilerService::CompilerService(ToolchainManager* toolchain, ProcessEngine* process,
                                 TaskExecutor* executor, QObject* parent)
    : QObject(parent), toolchain_(toolchain), process_(process), executor_(executor) {}

void CompilerService::build(const QString& workspaceDir, const QString& compilerStd,
                            const QString& compilerFlags, const QString& outputRelPath) {
  BuildResult failed;
  failed.error = QStringLiteral("编译服务未装配");
  if (!toolchain_ || !process_ || !executor_) {
    emit compileFinished(failed);
    return;
  }
  const QString compilerPath = toolchain_->compilerPath();
  if (compilerPath.isEmpty()) {
    failed.error = QStringLiteral("工具链不可用，无法编译");
    emit compileFinished(failed);
    return;
  }

  ProcessRequest request;
  request.programPath = compilerPath;
  QDir().mkpath(workspaceDir + QStringLiteral("/build"));
  request.args = {QStringLiteral("-std=") + compilerStd};
  request.args += compilerFlags.split(' ', Qt::SkipEmptyParts);
  // 强制注入 STL prelude，不改写题面 solution.cpp（TDD 6.6）
  const QString stlPrelude = resolveStlPrelude(workspaceDir);
  if (QFileInfo::exists(stlPrelude)) {
    request.args += {QStringLiteral("-include"), stlPrelude};
  }
  request.args += {QStringLiteral("solution.cpp"), QStringLiteral("main.cpp"), QStringLiteral("-o"),
                   workspaceDir + QLatin1Char('/') + outputRelPath};
  request.workingDirectory = workspaceDir;
  request.timeoutMs = timeoutMs_;  // 设置页可调（TDD 6.11）

  auto* processWatcher = new QFutureWatcher<ProcessResult>(this);
  QObject::connect(processWatcher, &QFutureWatcher<ProcessResult>::finished, this,
                   [this, processWatcher, workspaceDir]() {
                     const ProcessResult pr = processWatcher->result();
                     processWatcher->deleteLater();

                     BuildResult br;
                     br.exitCode = pr.exitCode;
                     br.stdoutData = pr.stdoutData;
                     br.stderrData = pr.stderrData;
                     br.durationMs = pr.durationMs;
                     if (!pr.started) {
                       br.error = pr.error;
                       emit compileFinished(br);
                       return;
                     }
                     if (pr.timedOut) {
                       br.error = QStringLiteral("编译超时");
                       emit compileFinished(br);
                       return;
                     }
                     br.success = pr.exitCode == 0;

                     // 错误解析放后台线程（TDD 6.12.2 TaskExecutor 依赖）。
                     auto* parseWatcher = new QFutureWatcher<QVector<CompileErrorItem>>(this);
                     QObject::connect(parseWatcher,
                                      &QFutureWatcher<QVector<CompileErrorItem>>::finished, this,
                                      [this, parseWatcher, br]() {
                                        BuildResult result = br;
                                        result.errors = parseWatcher->result();
                                        parseWatcher->deleteLater();
                                        emit compileFinished(result);
                                      });
                     parseWatcher->setFuture(executor_->run([stderrData = pr.stderrData]() {
                       return parseCompileErrors(stderrData);
                     }));
                   });
  processWatcher->setFuture(process_->run(request));
}

}  // namespace alg
