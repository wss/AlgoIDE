#include "infra/log_service.h"

#include <QCoreApplication>
#include <QDir>

#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

#include <vector>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {

constexpr const char* kPattern = "[%Y-%m-%d %H:%M:%S.%e] [%l] [%t] %v";
QString g_logFilePath;
QString g_logDir;

QString defaultLogDir() {
  const QString appData = qEnvironmentVariable("APPDATA");
  if (!appData.isEmpty()) return QDir(appData).filePath(QStringLiteral("AlgoIDE/logs"));
  return QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("logs"));
}

}  // namespace

void LogService::init(const QString& log_dir) {
  QString dir = log_dir;
  if (dir.isEmpty()) dir = defaultLogDir();
  g_logDir = dir;
  if (!QDir().mkpath(dir)) {
    const QString fallback =
        QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("logs"));
    QDir().mkpath(fallback);
    g_logDir = fallback;
  }

  std::vector<spdlog::sink_ptr> sinks;
#ifdef QT_DEBUG
  // 仅 Debug：控制台 sink。源码 /utf-8，消息为 UTF-8；需配合 main 里 SetConsoleOutputCP(CP_UTF8)。
  auto console = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
  console->set_pattern(kPattern);
  sinks.push_back(std::move(console));
#endif
  g_logFilePath = QDir(g_logDir).filePath("algoide.log");
  auto file = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
      g_logFilePath.toUtf8().constData(), 5 * 1024 * 1024, 3);
  file->set_pattern(kPattern);
  sinks.push_back(std::move(file));

  auto logger = std::make_shared<spdlog::logger>("algoide", sinks.begin(), sinks.end());
#ifdef QT_DEBUG
  logger->set_level(spdlog::level::debug);
  logger->flush_on(spdlog::level::debug);
#else
  logger->set_level(spdlog::level::info);
  logger->flush_on(spdlog::level::info);
#endif
  spdlog::set_default_logger(logger);
}

std::shared_ptr<spdlog::logger> LogService::logger() {
  return spdlog::default_logger();
}

QString LogService::logFilePath() {
  return g_logFilePath;
}

QString LogService::logDir() {
  return g_logDir;
}
