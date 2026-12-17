#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSyntaxHighlighter>
#include <QTemporaryDir>
#include <QTextDocument>

#include "plugins/plugin_manager.h"

using alg::editor::IEditorPlugin;
using alg::editor::PluginManager;

namespace {

// 内置插件 DLL 输出目录（CMake 注入：ALGOIDE_PLUGIN_DIR）
QString pluginDir() {
#ifdef ALGOIDE_PLUGIN_DIR
  return QStringLiteral(ALGOIDE_PLUGIN_DIR);
#else
  return {};
#endif
}

}  // namespace

class EditorPluginManagerTest : public ::testing::Test {
 protected:
  void SetUp() override {
    manager_ = new PluginManager;
  }

  void TearDown() override {
    delete manager_;
  }

  PluginManager* manager_ = nullptr;
};

TEST_F(EditorPluginManagerTest, LoadsBuiltinPluginsFromDirectory) {
  if (pluginDir().isEmpty()) GTEST_SKIP() << "ALGOIDE_PLUGIN_DIR not defined";
  ASSERT_TRUE(QDir(pluginDir()).exists());

  manager_->addSearchPath(pluginDir());
  const int count = manager_->loadAll();
  EXPECT_EQ(count, 2);  // cpp_highlight + cpp_completion

  // 基础接口信息
  bool sawHighlight = false;
  bool sawCompletion = false;
  for (IEditorPlugin* plugin : manager_->plugins()) {
    EXPECT_FALSE(plugin->pluginId().isEmpty());
    EXPECT_FALSE(plugin->pluginName().isEmpty());
    EXPECT_FALSE(plugin->pluginVersion().isEmpty());
    if (plugin->pluginId() == QLatin1String("builtin.cpp_highlight")) {
      sawHighlight = true;
      EXPECT_EQ(plugin->pluginVersion(), QStringLiteral("1.1.0"));
      EXPECT_TRUE(plugin->pluginDescription().contains(QStringLiteral("Raw")));
    }
    if (plugin->pluginId() == QLatin1String("builtin.cpp_completion")) {
      sawCompletion = true;
      EXPECT_EQ(plugin->pluginVersion(), QStringLiteral("1.2.0"));
      EXPECT_TRUE(plugin->pluginDescription().contains(QStringLiteral("类型感知")));
    }
  }
  EXPECT_TRUE(sawHighlight);
  EXPECT_TRUE(sawCompletion);

  // 能力查询
  EXPECT_EQ(manager_->highlightProviders().size(), 1);
  EXPECT_EQ(manager_->completionProviders().size(), 1);
  EXPECT_TRUE(manager_->loadErrors().isEmpty());
}

TEST_F(EditorPluginManagerTest, NoPluginsInEmptyDirectory) {
  QTemporaryDir emptyDir;
  ASSERT_TRUE(emptyDir.isValid());
  manager_->addSearchPath(emptyDir.path());
  EXPECT_EQ(manager_->loadAll(), 0);
  EXPECT_TRUE(manager_->plugins().isEmpty());
  EXPECT_TRUE(manager_->highlightProviders().isEmpty());
  EXPECT_TRUE(manager_->completionProviders().isEmpty());
}

TEST_F(EditorPluginManagerTest, InvalidPluginFileReportsError) {
  QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());
  // 写一个不是插件的 DLL 名文件（内容任意；QPluginLoader 会报错）
  QFile fake(dir.filePath(QStringLiteral("not_a_plugin.dll")));
  ASSERT_TRUE(fake.open(QIODevice::WriteOnly));
  fake.write("this is not a valid plugin");
  fake.close();

  manager_->addSearchPath(dir.path());
  EXPECT_EQ(manager_->loadAll(), 0);
  EXPECT_FALSE(manager_->loadErrors().isEmpty());
}

TEST_F(EditorPluginManagerTest, UnloadReleasesPlugins) {
  if (pluginDir().isEmpty()) GTEST_SKIP() << "ALGOIDE_PLUGIN_DIR not defined";
  manager_->addSearchPath(pluginDir());
  manager_->loadAll();
  EXPECT_EQ(manager_->plugins().size(), 2);
  manager_->unloadAll();
  EXPECT_TRUE(manager_->plugins().isEmpty());
  // 可重复加载（幂等：loadAll 先卸载旧实例）
  EXPECT_EQ(manager_->loadAll(), 2);
}

TEST_F(EditorPluginManagerTest, HighlightProviderCreatesHighlighter) {
  if (pluginDir().isEmpty()) GTEST_SKIP() << "ALGOIDE_PLUGIN_DIR not defined";
  manager_->addSearchPath(pluginDir());
  manager_->loadAll();

  auto providers = manager_->highlightProviders();
  ASSERT_EQ(providers.size(), 1);
  QTextDocument doc;
  QSyntaxHighlighter* highlighter = providers[0]->createHighlighter(&doc);
  ASSERT_NE(highlighter, nullptr);
  delete highlighter;
}

TEST_F(EditorPluginManagerTest, CompletionProviderAnswers) {
  if (pluginDir().isEmpty()) GTEST_SKIP() << "ALGOIDE_PLUGIN_DIR not defined";
  manager_->addSearchPath(pluginDir());
  manager_->loadAll();

  auto providers = manager_->completionProviders();
  ASSERT_EQ(providers.size(), 1);
  alg::editor::CompletionRequest request;
  request.fullText = QStringLiteral("ret");
  request.cursorPos = 3;
  const QVector<alg::editor::CompletionCandidate> candidates =
      providers[0]->complete(request);
  ASSERT_FALSE(candidates.isEmpty());
  EXPECT_EQ(candidates.first().text, QStringLiteral("return"));
}
