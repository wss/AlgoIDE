#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFuture>
#include <QFutureWatcher>
#include <QTemporaryDir>
#include <QTimer>

#include <gtest/gtest.h>

#include "core/test_driver/test_driver_generator.h"
#include "core/toolchain_manager.h"
#include "infra/process_engine.h"

namespace {

#ifndef ALGOIDE_SOURCE_DIR
#error "ALGOIDE_SOURCE_DIR 未定义（CMake 注入）"
#endif

bool writeFile(const QString& path, const QString& content) {
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
  return file.write(content.toUtf8()) == content.toUtf8().size();
}

alg::ProcessResult runSync(alg::ProcessEngine& engine, const alg::ProcessRequest& request) {
  QFutureWatcher<alg::ProcessResult> watcher;
  watcher.setFuture(engine.run(request));
  QEventLoop loop;
  QObject::connect(&watcher, &QFutureWatcher<alg::ProcessResult>::finished, &loop,
                   &QEventLoop::quit);
  QTimer timer;
  timer.setSingleShot(true);
  QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
  timer.start(90000);
  loop.exec();
  return watcher.result();
}

}  // namespace

TEST(DriverIntegrationTest, GeneratesCompilesAndRunsTwoSum) {
  alg::ToolchainManager toolchain;
  const auto tc = toolchain.detect();
  if (tc.status != alg::ToolchainStatus::Ready)
    GTEST_SKIP() << "当前环境没有可用 g++，跳过端到端编译测试";

  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  ASSERT_TRUE(QDir(dir.path()).mkpath("tests"));
  ASSERT_TRUE(QDir(dir.path()).mkpath("build"));

  ASSERT_TRUE(
      writeFile(dir.filePath("solution.cpp"),
                QStringLiteral("class Solution {\n"
                               "public:\n"
                               "    std::vector<int> twoSum(std::vector<int>& nums, int target) {\n"
                               "        for (int i = 0; i < (int)nums.size(); ++i)\n"
                               "            for (int j = i + 1; j < (int)nums.size(); ++j)\n"
                               "                if (nums[i] + nums[j] == target) return {i, j};\n"
                               "        return {};\n"
                               "    }\n"
                               "};\n")));
  ASSERT_TRUE(writeFile(dir.filePath("tests/case_001.in"),
                        QStringLiteral("nums = [2,7,11,15]\ntarget = 9\n")));
  // 位置模式：没有 "name =" 的行按签名顺序取值。
  ASSERT_TRUE(writeFile(dir.filePath("tests/case_002.in"), QStringLiteral("[1,2]\n3\n")));

  const QString meta = R"({"name":"twoSum","params":[{"name":"nums","type":"integer[]"},)"
                       R"({"name":"target","type":"integer"}],"return":{"type":"integer[]"}})";
  const auto driver = alg::test_driver::TestDriverGenerator::generateFromMetadata(meta);
  ASSERT_EQ(driver.mode, "auto");
  ASSERT_TRUE(writeFile(dir.filePath("main.cpp"), driver.source));

  const QString lcSupportDir = QString::fromUtf8(ALGOIDE_SOURCE_DIR) + "/src/resources";
  const QString exePath = dir.filePath("build/main.exe");

  alg::ProcessEngine engine;
  alg::ProcessRequest compile;
  compile.programPath = tc.compilerPath;
  compile.args = {"-std=c++17", "-O0", "-pipe", "-I", lcSupportDir, "main.cpp", "-o", exePath};
  compile.workingDirectory = dir.path();
  compile.timeoutMs = 60000;
  const auto buildResult = runSync(engine, compile);
  ASSERT_EQ(buildResult.exitCode, 0) << "编译失败:\n" << buildResult.stderrData.toStdString();

  alg::ProcessRequest runRequest;
  runRequest.programPath = exePath;
  runRequest.workingDirectory = dir.path();
  runRequest.timeoutMs = 15000;
  const auto runResult = runSync(engine, runRequest);
  ASSERT_EQ(runResult.exitCode, 0) << runResult.stderrData.toStdString();

  // Windows CRT 文本模式会把 \n 写成 \r\n；归一化后再断言（TDD 6.8 按行比较）。
  const QString output = QString::fromUtf8(runResult.stdoutData).replace("\r\n", "\n");
  EXPECT_TRUE(output.contains("---CASE 0---\n[0,1]")) << output.toStdString();
  EXPECT_TRUE(output.contains("---CASE 1---\n[0,1]")) << output.toStdString();

  // --case 单用例模式（TDD 6.4.2）：stdin 注入一组输入，只跑该组。
  alg::ProcessRequest single;
  single.programPath = exePath;
  single.workingDirectory = dir.path();
  single.timeoutMs = 15000;
  single.args = {"--case"};
  single.stdinData = "nums = [3,3]\ntarget = 6\n";
  const auto singleResult = runSync(engine, single);
  ASSERT_EQ(singleResult.exitCode, 0) << singleResult.stderrData.toStdString();
  const QString singleOutput = QString::fromUtf8(singleResult.stdoutData).replace("\r\n", "\n");
  EXPECT_TRUE(singleOutput.contains("---CASE 0---\n[0,1]")) << singleOutput.toStdString();

  // 输入格式错误 → 明确错误 + 非零退出码（不崩溃）
  alg::ProcessRequest bad;
  bad.programPath = exePath;
  bad.workingDirectory = dir.path();
  bad.timeoutMs = 15000;
  bad.args = {"--case"};
  bad.stdinData = "nums = [1,2]";
  const auto badResult = runSync(engine, bad);
  EXPECT_EQ(badResult.exitCode, 2);
  EXPECT_TRUE(QString::fromUtf8(badResult.stderrData).contains("case parse error"));
}
