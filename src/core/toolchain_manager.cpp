#include "core/toolchain_manager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>

#include "infra/log_service.h"

namespace alg {

ToolchainManager::ToolchainManager(QObject* parent) : QObject(parent) {}

ToolchainInfo ToolchainManager::detect(const QStringList& extraCandidates) {
  const QStringList dirs = defaultCandidates() + extraCandidates;
  QStringList seen;
  ToolchainInfo firstBroken;
  bool hasBroken = false;

  for (const QString& candidate : dirs) {
    QString gxx = candidate;
    if (!gxx.endsWith(QStringLiteral("g++.exe"), Qt::CaseInsensitive))
      gxx = QDir(candidate).filePath(QStringLiteral("g++.exe"));
    gxx = QDir::fromNativeSeparators(gxx);
    if (!QFileInfo::exists(gxx) || seen.contains(gxx)) continue;
    seen << gxx;

    const ToolchainInfo r = probeCompiler(gxx);
    if (r.status == ToolchainStatus::Ready) {
      info_ = r;
      LOG_INFO("toolchain ready: {} ({})", info_.compilerPath.toStdString(),
               info_.version.toStdString());
      emit statusChanged(info_);
      return info_;
    }
    if (!hasBroken) {
      firstBroken = r;
      hasBroken = true;
    }
  }

  info_ = hasBroken ? firstBroken : ToolchainInfo{};
  if (hasBroken) info_.status = ToolchainStatus::Broken;
  LOG_WARN("toolchain detect: {}", info_.status == ToolchainStatus::Broken ? "broken" : "missing");
  emit statusChanged(info_);
  return info_;
}

QStringList ToolchainManager::defaultCandidates() {
  QStringList dirs;
  const QString path = qEnvironmentVariable("PATH");
  for (const QString& entry : path.split(';', Qt::SkipEmptyParts))
    dirs << QDir::fromNativeSeparators(entry.trimmed());
  dirs << QDir(QCoreApplication::applicationDirPath())
              .filePath(QStringLiteral("toolchains/mingw/bin"));
  dirs << QStringLiteral("C:/mingw64/bin") << QStringLiteral("C:/msys64/mingw64/bin");
  return dirs;
}

ToolchainInfo ToolchainManager::probeCompiler(const QString& gxxPath) {
  ToolchainInfo info;
  info.compilerPath = QDir::fromNativeSeparators(gxxPath);
  info.binDir = QFileInfo(gxxPath).absolutePath();

  QProcess process;
  process.start(gxxPath, {QStringLiteral("--version")});
  if (!process.waitForStarted(5000)) {
    info.status = ToolchainStatus::Broken;
    info.error = process.errorString();
    return info;
  }
  process.waitForFinished(8000);
  const QByteArray output = process.readAllStandardOutput() + process.readAllStandardError();
  const QRegularExpression versionRe(QStringLiteral(R"((\d+)\.(\d+)\.(\d+))"));
  const QRegularExpressionMatch match = versionRe.match(QString::fromUtf8(output));
  if (process.exitCode() == 0 && match.hasMatch()) {
    info.status = ToolchainStatus::Ready;
    info.version = match.captured(0);
    const QString gdb = QDir(info.binDir).filePath(QStringLiteral("gdb.exe"));
    if (QFileInfo::exists(gdb)) info.debuggerPath = QDir::fromNativeSeparators(gdb);
  } else {
    info.status = ToolchainStatus::Broken;
    info.error = QString::fromUtf8(output.left(200)).trimmed();
  }
  return info;
}

}  // namespace alg
