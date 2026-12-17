#include <QFileInfo>
#include <QScopeGuard>
#include <QString>
#include <QTemporaryDir>

#include <gtest/gtest.h>

#include "infra/log_service.h"

namespace {

TEST(LogServiceTest, WritesRotatingLogFile) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());

  LogService::init(dir.path());
  const auto clearSinks = qScopeGuard([] {
    const auto logger = LogService::logger();
    logger->flush();
    logger->sinks().clear();
  });
  LOG_INFO("test message {}", 42);

  const QString log_path = dir.filePath("algoide.log");
  ASSERT_TRUE(QFileInfo::exists(log_path)) << "log file should exist at " << log_path.toStdString();
  EXPECT_GT(QFileInfo(log_path).size(), 0) << "log content should be flushed";

  QFile file(log_path);
  ASSERT_TRUE(file.open(QIODevice::ReadOnly));
  const QString content = QString::fromUtf8(file.readAll());
  EXPECT_TRUE(content.contains("test message 42"));
}

TEST(LogServiceTest, ExposesDefaultLogger) {
  EXPECT_TRUE(LogService::logger() != nullptr);
  EXPECT_EQ(LogService::logger()->name(), "algoide");
}

}  // namespace
