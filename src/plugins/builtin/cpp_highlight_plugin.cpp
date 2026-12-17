#include "plugins/builtin/cpp_highlight_plugin.h"

#include "plugins/builtin/cpp_highlighter.h"

namespace alg::editor {

QString CppHighlightPlugin::pluginId() const {
  return QStringLiteral("builtin.cpp_highlight");
}

QString CppHighlightPlugin::pluginName() const {
  return tr("C++ 语法高亮");
}

QString CppHighlightPlugin::pluginVersion() const {
  return QStringLiteral("1.1.0");
}

QString CppHighlightPlugin::pluginDescription() const {
  return tr("C++ 关键字/内置及自定义类型/函数/数字/普通及 Raw 字符串/注释/预处理器着色");
}

Capabilities CppHighlightPlugin::capabilities() const {
  return Capability::SyntaxHighlight;
}

int CppHighlightPlugin::priority() const {
  return 100;
}

QSyntaxHighlighter* CppHighlightPlugin::createHighlighter(QTextDocument* document) {
  return new CppHighlighter(document);
}

}  // namespace alg::editor
