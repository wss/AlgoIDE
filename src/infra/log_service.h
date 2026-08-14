#pragma once

#include <memory>

#include <QString>

#include <spdlog/spdlog.h>

// 日志服务：控制台 + 滚动文件双 sink（TDD 4 / 25.4）。
// 应用层统一通过 LOG_* 宏记录，路径由 Application 装配时初始化。
class LogService {
 public:
  static void init(const QString& log_dir);
  static std::shared_ptr<spdlog::logger> logger();
  // 当前日志文件绝对路径（LogPanel 增量 tail 用；未 init 时为空）
  static QString logFilePath();
};

#define LOG_DEBUG(...) SPDLOG_LOGGER_DEBUG(LogService::logger(), __VA_ARGS__)
#define LOG_INFO(...) SPDLOG_LOGGER_INFO(LogService::logger(), __VA_ARGS__)
#define LOG_WARN(...) SPDLOG_LOGGER_WARN(LogService::logger(), __VA_ARGS__)
#define LOG_ERROR(...) SPDLOG_LOGGER_ERROR(LogService::logger(), __VA_ARGS__)
