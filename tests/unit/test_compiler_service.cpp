#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>

#include <gtest/gtest.h>

#include "core/compiler_service.h"
#include "core/toolchain_manager.h"
#include "infra/process_engine.h"
#include "infra/task_executor.h"

namespace {

bool writeFile(const QString& path, const QString& content) {
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
  return file.write(content.toUtf8()) == content.toUtf8().size();
}

QStringList candidates() {
  QStringList dirs;
  const QString fromEnv = qEnvironmentVariable("ALGOIDE_TEST_GXX");
  if (!fromEnv.isEmpty()) {
    if (fromEnv.endsWith(QStringLiteral("g++.exe"), Qt::CaseInsensitive))
      dirs << QFileInfo(fromEnv).absolutePath();
    else
      dirs << fromEnv;
  }
  const QString path = qEnvironmentVariable("PATH");
  for (const QString& entry : path.split(';', Qt::SkipEmptyParts))
    dirs << QDir::fromNativeSeparators(entry.trimmed());
  return dirs;
}

}  // namespace

TEST(CompilerServiceTest, BuildsValidWorkspace) {
  alg::ToolchainManager toolchain;
  if (toolchain.detect(candidates()).status != alg::ToolchainStatus::Ready)
    GTEST_SKIP() << "当前环境没有可用 g++，跳过编译测试";

  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  ASSERT_TRUE(QDir(dir.path()).mkpath("build"));
  ASSERT_TRUE(writeFile(dir.filePath("solution.cpp"),
                        "class Solution {\n"
                        "public:\n"
                        "    int answer() const { return 42; }\n"
                        "};\n"));
  ASSERT_TRUE(writeFile(dir.filePath("main.cpp"),
                        "#include \"solution.cpp\"\n"
                        "int main() { Solution s; return s.answer() == 42 ? 0 : 1; }\n"));

  alg::ProcessEngine process;
  alg::TaskExecutor executor;
  alg::CompilerService compiler(&toolchain, &process, &executor);
  QSignalSpy spy(&compiler, &alg::CompilerService::compileFinished);

  compiler.build(dir.path());
  ASSERT_TRUE(spy.wait(60000));
  ASSERT_EQ(spy.count(), 1);
  const auto result = spy.at(0).at(0).value<alg::BuildResult>();
  EXPECT_TRUE(result.success) << result.stderrData.toStdString();
  EXPECT_EQ(result.exitCode, 0);
  EXPECT_TRUE(QFileInfo::exists(dir.filePath("build/main.exe")));
}

TEST(CompilerServiceTest, ReportsCompileErrors) {
  alg::ToolchainManager toolchain;
  if (toolchain.detect(candidates()).status != alg::ToolchainStatus::Ready)
    GTEST_SKIP() << "当前环境没有可用 g++，跳过编译测试";

  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  ASSERT_TRUE(QDir(dir.path()).mkpath("build"));
  ASSERT_TRUE(writeFile(dir.filePath("solution.cpp"),
                        "class Solution {\n"));  // 故意不闭合
  ASSERT_TRUE(
      writeFile(dir.filePath("main.cpp"), "#include \"solution.cpp\"\nint main() { return 0; }\n"));

  alg::ProcessEngine process;
  alg::TaskExecutor executor;
  alg::CompilerService compiler(&toolchain, &process, &executor);
  QSignalSpy spy(&compiler, &alg::CompilerService::compileFinished);

  compiler.build(dir.path());
  ASSERT_TRUE(spy.wait(60000));
  ASSERT_EQ(spy.count(), 1);
  const auto result = spy.at(0).at(0).value<alg::BuildResult>();
  EXPECT_FALSE(result.success);
  ASSERT_FALSE(result.errors.isEmpty());
  EXPECT_TRUE(result.errors.at(0).file.contains("solution.cpp"));
  EXPECT_GE(result.errors.at(0).line, 1);
}

TEST(CompilerServiceTest, BuildsWithoutExplicitStlIncludes) {
  alg::ToolchainManager toolchain;
  if (toolchain.detect(candidates()).status != alg::ToolchainStatus::Ready)
    GTEST_SKIP() << "当前环境没有可用 g++，跳过编译测试";

  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  ASSERT_TRUE(QDir(dir.path()).mkpath("build"));
  // 故意不写 #include：依赖 CompilerService -include algoide_stl.h
  ASSERT_TRUE(writeFile(dir.filePath("solution.cpp"),
                        "class Solution {\n"
                        "public:\n"
                        "    int sizeOf(vector<int>& a) { return (int)a.size(); }\n"
                        "};\n"));
  ASSERT_TRUE(writeFile(dir.filePath("main.cpp"),
                        "#include \"solution.cpp\"\n"
                        "int main() {\n"
                        "  Solution s;\n"
                        "  vector<int> a{1,2,3};\n"
                        "  return s.sizeOf(a) == 3 ? 0 : 1;\n"
                        "}\n"));

  alg::ProcessEngine process;
  alg::TaskExecutor executor;
  alg::CompilerService compiler(&toolchain, &process, &executor);
  QSignalSpy spy(&compiler, &alg::CompilerService::compileFinished);

  compiler.build(dir.path());
  ASSERT_TRUE(spy.wait(60000));
  ASSERT_EQ(spy.count(), 1);
  const auto result = spy.at(0).at(0).value<alg::BuildResult>();
  EXPECT_TRUE(result.success) << result.stderrData.toStdString();
  EXPECT_EQ(result.exitCode, 0);
}

TEST(CompilerServiceTest, ReportsMissingToolchain) {
  alg::ToolchainManager toolchain;  // 未 detect → compilerPath 为空
  alg::ProcessEngine process;
  alg::TaskExecutor executor;
  alg::CompilerService compiler(&toolchain, &process, &executor);
  QSignalSpy spy(&compiler, &alg::CompilerService::compileFinished);

  compiler.build(QDir::tempPath());
  ASSERT_EQ(spy.count(), 1);
  const auto result = spy.at(0).at(0).value<alg::BuildResult>();
  EXPECT_FALSE(result.success);
  EXPECT_FALSE(result.error.isEmpty());
}
