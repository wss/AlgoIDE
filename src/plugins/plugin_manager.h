#pragma once

#include <QObject>
#include <QStringList>
#include <QVector>

#include "plugins/editor_plugin_api.h"

class QCoreApplication;
class QPluginLoader;

namespace alg::editor {

// 编辑器插件管理器（TDD 6.13）：QPluginLoader 扫描插件目录，加载实现
// IEditorPlugin 的动态插件，并按能力/优先级提供查询。
//
// 生命周期：由 Application 装配（构造注入到 CodeEditorView，禁止服务定位器）。
// 卸载（unloadAll / 析构）会先调用插件 shutdown()。
class PluginManager : public QObject {
  Q_OBJECT

 public:
  explicit PluginManager(QObject* parent = nullptr);
  ~PluginManager() override;

  // 默认搜索路径：<应用目录>/plugins/editor（内置插件部署位置）。
  static QStringList defaultSearchPaths();
  // 追加搜索目录（如用户插件目录 / 测试目录）。
  void addSearchPath(const QString& dir);

  // 扫描全部目录并加载插件；返回成功加载的插件数量。
  int loadAll();
  void unloadAll();

  // 已加载插件（按加载顺序）
  QVector<IEditorPlugin*> plugins() const;
  // 高亮提供者（priority 降序）
  QVector<ISyntaxHighlightProvider*> highlightProviders() const;
  // 补全提供者（priority 降序）
  QVector<ICompletionProvider*> completionProviders() const;
  // 加载过程中的错误信息（路径 + 原因），供 UI/日志展示。
  QStringList loadErrors() const;

 private:
  struct Entry {
    QString path;
    QPluginLoader* loader = nullptr;
    QObject* instance = nullptr;
    IEditorPlugin* plugin = nullptr;
  };

  bool loadPluginFile(const QString& path);
  void unload(Entry& entry);
  IEditorPlugin* pluginForInstance(const QObject* instance) const;

  QStringList searchPaths_;
  QVector<Entry> entries_;
  QStringList loadErrors_;
};

}  // namespace alg::editor
