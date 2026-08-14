#pragma once

#include <QObject>

#include "plugins/editor_plugin_api.h"

namespace alg::editor {

// 内置插件：C++ 自动补全（TDD 6.13）。
// 补全逻辑见 CppCompletionEngine（纯函数）；本类仅做插件壳 + 聚合入口。
class CppCompletionPlugin : public QObject,
                            public IEditorPlugin,
                            public ICompletionProvider {
  Q_OBJECT
  Q_PLUGIN_METADATA(IID "org.algoide.EditorPlugin/1.0" FILE "cpp_completion.json")
  Q_INTERFACES(alg::editor::IEditorPlugin alg::editor::ICompletionProvider)

 public:
  QString pluginId() const override;
  QString pluginName() const override;
  QString pluginVersion() const override;
  QString pluginDescription() const override;
  Capabilities capabilities() const override;
  int priority() const override;

  QVector<CompletionCandidate> complete(const CompletionRequest& request) override;
};

}  // namespace alg::editor
