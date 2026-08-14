#pragma once

#include <QObject>

#include "plugins/editor_plugin_api.h"

namespace alg::editor {

// 内置插件：C++ 语法高亮（TDD 6.13）。
// 动态库形态（qt_add_plugin）随应用分发到 plugins/editor/，
// 与第三方插件走同一条 PluginManager 加载通道。
class CppHighlightPlugin : public QObject,
                           public IEditorPlugin,
                           public ISyntaxHighlightProvider {
  Q_OBJECT
  Q_PLUGIN_METADATA(IID "org.algoide.EditorPlugin/1.0" FILE "cpp_highlight.json")
  Q_INTERFACES(alg::editor::IEditorPlugin alg::editor::ISyntaxHighlightProvider)

 public:
  QString pluginId() const override;
  QString pluginName() const override;
  QString pluginVersion() const override;
  QString pluginDescription() const override;
  Capabilities capabilities() const override;
  int priority() const override;

  QSyntaxHighlighter* createHighlighter(QTextDocument* document) override;
};

}  // namespace alg::editor
