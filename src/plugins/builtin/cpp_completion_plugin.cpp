#include "plugins/builtin/cpp_completion_plugin.h"

#include "plugins/builtin/cpp_completion_engine.h"

namespace alg::editor {

QString CppCompletionPlugin::pluginId() const {
  return QStringLiteral("builtin.cpp_completion");
}

QString CppCompletionPlugin::pluginName() const {
  return tr("C++ 自动补全");
}

QString CppCompletionPlugin::pluginVersion() const {
  return QStringLiteral("1.1.0");
}

QString CppCompletionPlugin::pluginDescription() const {
  return tr("关键字/类型/std 成员/容器成员/LeetCode 结构成员/库函数/代码片段/文档标识符补全");
}

Capabilities CppCompletionPlugin::capabilities() const {
  return Capability::Completion;
}

int CppCompletionPlugin::priority() const {
  return 100;
}

QVector<CompletionCandidate> CppCompletionPlugin::complete(const CompletionRequest& request) {
  return CppCompletionEngine::complete(request.fullText, request.cursorPos);
}

}  // namespace alg::editor
