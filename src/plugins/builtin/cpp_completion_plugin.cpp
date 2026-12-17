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
  return QStringLiteral("1.2.0");
}

QString CppCompletionPlugin::pluginDescription() const {
  return tr("关键字/std 成员/变量类型感知成员/库函数/代码片段/文档标识符补全，支持成员与限定名即时触发");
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
