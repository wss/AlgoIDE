#include "plugins/plugin_manager.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QPluginLoader>

#include <algorithm>

#include "infra/log_service.h"

namespace alg::editor {

PluginManager::PluginManager(QObject* parent) : QObject(parent) {}

PluginManager::~PluginManager() {
  unloadAll();
}

QStringList PluginManager::defaultSearchPaths() {
  QStringList paths;
  paths << QDir(QCoreApplication::applicationDirPath())
               .filePath(QStringLiteral("plugins/editor"));
  return paths;
}

void PluginManager::addSearchPath(const QString& dir) {
  if (!dir.isEmpty() && !searchPaths_.contains(dir)) searchPaths_ << dir;
}

int PluginManager::loadAll() {
  loadErrors_.clear();
  // 幂等：重复调用前先卸载（防止重复加载同一 DLL）。
  unloadAll();

  for (const QString& dir : searchPaths_) {
    QDirIterator it(dir, {QStringLiteral("*.dll")}, QDir::Files);
    while (it.hasNext()) {
      const QString path = it.next();
      if (loadPluginFile(path)) {
        LOG_INFO("editor plugin loaded: {}", path.toStdString());
      } else {
        LOG_WARN("editor plugin load failed: {}", path.toStdString());
      }
    }
  }
  return entries_.size();
}

void PluginManager::unloadAll() {
  // 逆序卸载（后加载先卸载），并调用 shutdown。
  for (int i = entries_.size() - 1; i >= 0; --i) unload(entries_[i]);
  entries_.clear();
}

QVector<IEditorPlugin*> PluginManager::plugins() const {
  QVector<IEditorPlugin*> result;
  result.reserve(entries_.size());
  for (const Entry& e : entries_) result << e.plugin;
  return result;
}

QVector<ISyntaxHighlightProvider*> PluginManager::highlightProviders() const {
  QVector<ISyntaxHighlightProvider*> result;
  for (const Entry& e : entries_)
    if (e.plugin->capabilities().testFlag(Capability::SyntaxHighlight))
      if (auto* provider = qobject_cast<ISyntaxHighlightProvider*>(e.instance))
        result << provider;
  std::stable_sort(result.begin(), result.end(), [this](auto* a, auto* b) {
    return pluginForInstance(dynamic_cast<const QObject*>(a))->priority() >
           pluginForInstance(dynamic_cast<const QObject*>(b))->priority();
  });
  return result;
}

QVector<ICompletionProvider*> PluginManager::completionProviders() const {
  QVector<ICompletionProvider*> result;
  for (const Entry& e : entries_)
    if (e.plugin->capabilities().testFlag(Capability::Completion))
      if (auto* provider = qobject_cast<ICompletionProvider*>(e.instance))
        result << provider;
  std::stable_sort(result.begin(), result.end(), [this](auto* a, auto* b) {
    return pluginForInstance(dynamic_cast<const QObject*>(a))->priority() >
           pluginForInstance(dynamic_cast<const QObject*>(b))->priority();
  });
  return result;
}

QStringList PluginManager::loadErrors() const {
  return loadErrors_;
}

bool PluginManager::loadPluginFile(const QString& path) {
  auto* loader = new QPluginLoader(path, this);
  QObject* instance = loader->instance();
  if (!instance) {
    loadErrors_ << tr("%1：%2").arg(path, loader->errorString());
    delete loader;
    return false;
  }
  auto* plugin = qobject_cast<IEditorPlugin*>(instance);
  if (!plugin) {
    loadErrors_ << tr("%1：不是有效的编辑器插件（缺少 IEditorPlugin 接口）").arg(path);
    loader->unload();
    delete loader;
    return false;
  }
  if (!plugin->initialize()) {
    loadErrors_ << tr("%1：插件初始化失败").arg(path);
    loader->unload();
    delete loader;
    return false;
  }
  Entry entry{path, loader, instance, plugin};
  entries_ << entry;
  return true;
}

void PluginManager::unload(Entry& entry) {
  if (!entry.loader) return;
  if (entry.plugin) entry.plugin->shutdown();
  // 先置空引用再卸载，避免 QPluginLoader 析构阶段访问已卸载符号。
  entry.plugin = nullptr;
  entry.instance = nullptr;
  entry.loader->unload();
  delete entry.loader;
  entry.loader = nullptr;
}

IEditorPlugin* PluginManager::pluginForInstance(const QObject* instance) const {
  for (const Entry& e : entries_)
    if (e.instance == instance) return e.plugin;
  return nullptr;
}

}  // namespace alg::editor
