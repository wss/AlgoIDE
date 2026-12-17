#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "core/gdb_mi.h"
#include "core/gdb_mi_session.h"

using alg::miField;
using alg::parseMiResultClass;
using alg::parseMiStack;
using alg::parseMiStopped;
using alg::parseMiVariables;
using alg::isMiPrompt;
using alg::MiStopped;

TEST(GdbMiSessionTest, DetectsOnlyCompleteBundledPython) {
  QTemporaryDir temp;
  ASSERT_TRUE(temp.isValid());
  QDir root(temp.path());
  ASSERT_TRUE(root.mkpath(QStringLiteral("bin")));
  ASSERT_TRUE(root.mkpath(QStringLiteral("lib/python3.9")));
  const QString runtime = root.filePath(QStringLiteral("bin/libpython3.9.dll"));
  const QString stdlib = root.filePath(QStringLiteral("lib/python3.9/os.py"));
  QFile runtimeFile(runtime);
  ASSERT_TRUE(runtimeFile.open(QIODevice::WriteOnly));
  runtimeFile.close();
  QFile stdlibFile(stdlib);
  ASSERT_TRUE(stdlibFile.open(QIODevice::WriteOnly));
  stdlibFile.close();

#ifdef Q_OS_WIN
  const QString gdbPath = root.filePath(QStringLiteral("bin/gdb.exe"));
  EXPECT_EQ(alg::GdbMiSession::bundledPythonHome(gdbPath),
            QDir::toNativeSeparators(root.absolutePath()));
  ASSERT_TRUE(QFile::remove(runtime));
  EXPECT_TRUE(alg::GdbMiSession::bundledPythonHome(gdbPath).isEmpty());
#else
  EXPECT_TRUE(alg::GdbMiSession::bundledPythonHome(
                  root.filePath(QStringLiteral("bin/gdb"))).isEmpty());
#endif
}

TEST(GdbMiTest, ParsesStoppedBreakpoint) {
  const QString line =
      QStringLiteral("*stopped,reason=\"breakpoint-hit\",frame={addr=\"0x1\",func=\"twoSum\","
                     "args=[],file=\"solution.cpp\",fullname=\"/tmp/solution.cpp\",line=\"12\"}");
  MiStopped st;
  ASSERT_TRUE(parseMiStopped(line, &st));
  EXPECT_EQ(st.reason, QStringLiteral("breakpoint-hit"));
  EXPECT_EQ(st.func, QStringLiteral("twoSum"));
  EXPECT_EQ(st.file, QStringLiteral("solution.cpp"));
  EXPECT_EQ(st.line, 12);
}

TEST(GdbMiTest, ParsesStackFrames) {
  const QString payload =
      QStringLiteral("stack=[frame={level=\"0\",func=\"twoSum\",file=\"solution.cpp\",line=\"12\"},"
                     "frame={level=\"1\",func=\"main\",file=\"main.cpp\",line=\"40\"}]");
  const auto frames = parseMiStack(payload);
  ASSERT_EQ(frames.size(), 2);
  EXPECT_EQ(frames[0].func, QStringLiteral("twoSum"));
  EXPECT_EQ(frames[0].line, 12);
  EXPECT_EQ(frames[1].func, QStringLiteral("main"));
  EXPECT_EQ(frames[1].level, 1);
}

TEST(GdbMiTest, ParsesStackWithNestedArgs) {
  const QString payload = QStringLiteral(
      "stack=[frame={level=\"0\",func=\"twoSum\",args=[{name=\"nums\",value=\"{size=2}\"},"
      "{name=\"target\",value=\"9\"}],file=\"solution.cpp\",line=\"12\"},"
      "frame={level=\"1\",func=\"main\",file=\"main.cpp\",line=\"40\"}]");
  const auto frames = parseMiStack(payload);
  ASSERT_EQ(frames.size(), 2);
  EXPECT_EQ(frames[0].func, QStringLiteral("twoSum"));
  EXPECT_EQ(frames[0].file, QStringLiteral("solution.cpp"));
  EXPECT_EQ(frames[0].line, 12);
  EXPECT_EQ(frames[1].func, QStringLiteral("main"));
}

TEST(GdbMiTest, ParsesLocalsWithTypeField) {
  const auto vars = parseMiVariables(QStringLiteral(
      "variables=[{name=\"nums\",arg=\"1\",type=\"vector<int> &\",value=\"{size=2}\"},"
      "{name=\"i\",type=\"int\",value=\"0\"}]"));
  ASSERT_EQ(vars.size(), 2);
  EXPECT_EQ(vars[0].name, QStringLiteral("nums"));
  EXPECT_EQ(vars[0].value, QStringLiteral("{size=2}"));
  EXPECT_EQ(vars[1].name, QStringLiteral("i"));
  EXPECT_EQ(vars[1].value, QStringLiteral("0"));
}

TEST(GdbMiTest, ParsesLocalsAndPrompt) {
  const auto vars = parseMiVariables(
      QStringLiteral("variables=[{name=\"target\",value=\"9\"},{name=\"nums\",value=\"{size=2}\"}]"));
  ASSERT_EQ(vars.size(), 2);
  EXPECT_EQ(vars[0].name, QStringLiteral("target"));
  EXPECT_EQ(vars[0].value, QStringLiteral("9"));
  EXPECT_TRUE(isMiPrompt(QStringLiteral("(gdb)")));
  QString cls, payload;
  ASSERT_TRUE(parseMiResultClass(QStringLiteral("12^done,value=\"1\""), &cls, &payload));
  EXPECT_EQ(cls, QStringLiteral("done"));
  EXPECT_EQ(miField(payload, QStringLiteral("value")), QStringLiteral("1"));
}
