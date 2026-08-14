#pragma once

#include <QString>

#include "plugins/editor_plugin_api.h"

namespace alg::editor {

// C++ 补全引擎（TDD 6.13 内置插件核心逻辑，纯函数可独立单测）。
//
// 候选来源（neovim 风格聚合）：
//   1. C++ 关键字 / 内置类型 / 常量（cpp_tokens.h）
//   2. 当前文档已出现的标识符（变量 / 函数，按出现频次加权）
//   3. `std::` 限定前缀 → std 常用成员
//   4. `.` / `->` 成员访问 → 容器成员 + LeetCode 高频结构成员（检测到 ListNode/TreeNode 时）
class CppCompletionEngine {
 public:
  // 光标前上下文解析结果
  struct Context {
    QString prefix;          // 待补全前缀（不含 ::）
    QString qualifier;       // "std" 等限定名（检测到 "xxx::" 时），空 = 无限定
    bool memberAccess = false;  // 光标前是 . 或 ->
  };

  // 从全文 + 光标位置解析上下文（prefix/qualifier/memberAccess）。
  static Context analyzeContext(const QString& text, int cursorPos);

  // 聚合全部候选并按前缀过滤、排序、去重（上限 limit 条）。
  static QVector<CompletionCandidate> complete(const QString& fullText, int cursorPos,
                                               int limit = 200);

  // 对多来源聚合的候选做统一排序/去重（编辑器聚合多插件结果时复用；
  // 排序规则：精确前缀 > kind 权重 > 文本长度 > 字典序）。
  static QVector<CompletionCandidate> filterAndSort(QVector<CompletionCandidate> candidates,
                                                    const QString& prefix, int limit = 200);

 private:
  static QVector<CompletionCandidate> collectFromDocument(const QString& fullText);
};

}  // namespace alg::editor
