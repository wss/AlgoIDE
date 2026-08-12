#include <QDir>
#include <QFileInfo>

#include <gtest/gtest.h>

#include "core/toolchain_manager.h"

namespace {

QStringList candidateDirs() {
  QStringList dirs;
  const QString fromEnv = qEnvironmentVariable("ALGOIDE_TEST_GXX");
  if (!fromEnv.isEmpty())
    dirs << (fromEnv.endsWith(QStringLiteral("g++.exe"), Qt::CaseInsensitive) ? fromEnv : fromEnv);
  const QString path = qEnvironmentVariable("PATH");
  for (const QString& entry : path.split(';', Qt::SkipEmptyParts))
    dirs << QDir::fromNativeSeparators(entry.trimmed());
  // 本机开发工具链（AGENTS.md）：与 Qt 预编译库 ABI 匹配的 MinGW。
  dirs << QStringLiteral("E:/CPPLibs/Qt/Tools/mingw1310_64/bin");
  return dirs;
}

}  // namespace

TEST(ToolchainManagerTest, DetectsGxxOnKnownCandidates) {
  alg::ToolchainManager manager;
  const auto info = manager.detect(candidateDirs());
  if (info.status != alg::ToolchainStatus::Ready) {
    GTEST_SKIP() << "当前环境没有可用 g++，跳过检测断言";
  }
  EXPECT_EQ(info.status, alg::ToolchainStatus::Ready);
  EXPECT_TRUE(info.compilerPath.endsWith(QStringLiteral("g++.exe"), Qt::CaseInsensitive));
  EXPECT_FALSE(info.version.isEmpty());
  EXPECT_TRUE(info.binDir.contains("mingw", Qt::CaseInsensitive) || !info.binDir.isEmpty());
}

TEST(ToolchainManagerTest, ReportsStatusOnDetect) {
  alg::ToolchainManager manager;
  const auto info = manager.detect(candidateDirs());
  EXPECT_EQ(manager.info().status, info.status);
}

TEST(ToolchainManagerTest, BogusCandidateDoesNotCrash) {
  alg::ToolchainManager manager;
  const auto info = manager.detect({QStringLiteral("Z:/definitely/not/a/toolchain")});
  EXPECT_TRUE(info.status == alg::ToolchainStatus::Ready ||
              info.status == alg::ToolchainStatus::Missing ||
              info.status == alg::ToolchainStatus::Broken);
}
