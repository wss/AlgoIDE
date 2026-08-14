#include "infra/log_service.h"

#include <QDir>

#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

namespace {

constexpr const char* kPattern = "[%Y-%m-%d %H:%M:%S.%e] [%l] [%t] %v";
QString g_logFilePath;

}  // namespace

void LogService::init(const QString& log_dir) {
  QDir().mkpath(log_dir);

  auto console = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
  g_logFilePath = QDir(log_dir).filePath("algoide.log");
  auto file = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
      g_logFilePath.toStdString(), 5 * 1024 * 1024, 3);

  auto logger = std::make_shared<spdlog::logger>("algoide", spdlog::sinks_init_list{console, file});
  logger->set_pattern(kPattern);
#ifdef QT_DEBUG
  logger->set_level(spdlog::level::debug);  // 开发构建：输出 DEBUG 级运行时日志
#else
  logger->set_level(spdlog::level::info);
#endif
  logger->flush_on(spdlog::level::info);
  spdlog::set_default_logger(logger);
}

std::shared_ptr<spdlog::logger> LogService::logger() {
  return spdlog::default_logger();
}

QString LogService::logFilePath() {
  return g_logFilePath;
}
