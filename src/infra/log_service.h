#pragma once

#include <memory>

#include <QString>

#include <spdlog/spdlog.h>

// 日志服务：滚动文件始终写入；控制台 sink 仅 Debug 构建（Release 无控制台窗口）。
// 应用层统一通过 LOG_* 宏记录。文件为 UTF-8；Debug 控制台需 CP_UTF8。
// 审计 M12：日志目录默认 %APPDATA%/AlgoIDE/logs（空参数时），不再放 exe 旁。
class LogService {
 public:
  static void init(const QString& log_dir = QString());
  static std::shared_ptr<spdlog::logger> logger();
  // 当前日志文件绝对路径（LogPanel 增量 tail 用；未 init 时为空）
  static QString logFilePath();
  // 日志目录（「打开日志目录」入口用；未 init 时为空）
  static QString logDir();
};

#define LOG_DEBUG(...) SPDLOG_LOGGER_DEBUG(LogService::logger(), __VA_ARGS__)
#define LOG_INFO(...) SPDLOG_LOGGER_INFO(LogService::logger(), __VA_ARGS__)
#define LOG_WARN(...) SPDLOG_LOGGER_WARN(LogService::logger(), __VA_ARGS__)
#define LOG_ERROR(...) SPDLOG_LOGGER_ERROR(LogService::logger(), __VA_ARGS__)
