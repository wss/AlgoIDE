#pragma once

#include <QFlags>
#include <QMetaType>
#include <QObject>
#include <QString>
#include <QVector>

class QSyntaxHighlighter;
class QTextDocument;

// ============================================================================
// 编辑器插件 SDK（TDD 6.13）
//
// 参考 Qt 插件体系（Q_PLUGIN_METADATA / QPluginLoader / Q_DECLARE_INTERFACE）
// 与 neovim 的"能力由内置插件交付"思想：
//   - 编辑器核心（CodeEditorView）只负责文本编辑与交互骨架；
//   - 语法高亮、自动补全等能力由实现下列接口的插件提供；
//   - 内置插件与第三方插件走同一条加载通道（PluginManager），
//     插件缺失时编辑器退化为纯文本编辑（不阻塞核心功能）。
//
// 扩展新能力 = 新增一个接口（IEditorXxx） + 在 Capability 枚举登记 +
// 在 PluginManager 增加查询方法；插件类多重继承 QObject + 接口即可。
// ============================================================================

namespace alg::editor {

// 插件对象 IID（Q_DECLARE_INTERFACE / Q_PLUGIN_METADATA 共用）
inline constexpr const char* kEditorPluginIid = "org.algoide.EditorPlugin/1.0";
// 各能力接口 IID
inline constexpr const char* kSyntaxHighlightProviderIid =
    "org.algoide.EditorPlugin.SyntaxHighlight/1.0";
inline constexpr const char* kCompletionProviderIid =
    "org.algoide.EditorPlugin.Completion/1.0";

// 能力位图：一个插件可同时提供多种能力。
enum class Capability : quint32 {
  None = 0x0,
  SyntaxHighlight = 0x1,
  Completion = 0x2,
};
Q_DECLARE_FLAGS(Capabilities, Capability)
Q_DECLARE_OPERATORS_FOR_FLAGS(Capabilities)

// 补全候选（跨插件边界传递，纯值类型）
struct CompletionCandidate {
  QString text;     // 接受后插入的文本
  QString display;  // 弹出菜单展示文本（默认与 text 相同）
  QString kind;     // snippet / keyword / type / function / variable / member / constant
  QString detail;   // 右侧灰字说明（可为空）
  // 接受后光标相对插入起点的偏移（-1 = 光标停在文本末尾）。
  // 代码片段用占位符 $0 在模板中标记最终光标位置（引擎计算并移除）。
  int cursorOffset = -1;

  bool operator==(const CompletionCandidate& other) const {
    return text == other.text && kind == other.kind;
  }
};

// 补全请求上下文：provider 据全文与光标位置自行解析前缀/上下文。
struct CompletionRequest {
  QString fullText;   // 编辑器全文
  int cursorPos = 0;  // 光标位置（QString UTF-16 索引）
  int lineNumber = 0; // 光标所在行（0-based）
};

// ---------------------------------------------------------------------------
// IEditorPlugin：所有编辑器插件必须实现的基础接口。
// ---------------------------------------------------------------------------
class IEditorPlugin {
 public:
  virtual ~IEditorPlugin() = default;

  virtual QString pluginId() const = 0;           // 全局唯一，如 "builtin.cpp_highlight"
  virtual QString pluginName() const = 0;         // 展示名，如 "C++ 语法高亮"
  virtual QString pluginVersion() const = 0;      // 语义化版本
  virtual QString pluginDescription() const = 0;  // 一句话说明
  virtual Capabilities capabilities() const = 0;  // 提供的能力位图
  virtual int priority() const { return 100; }    // 数值大者优先（同能力多插件时排序）

  // 生命周期：加载成功后调用；返回 false 视为加载失败（PluginManager 卸载）。
  virtual bool initialize() { return true; }
  virtual void shutdown() {}
};

// ---------------------------------------------------------------------------
// ISyntaxHighlightProvider：语法高亮能力。
// ---------------------------------------------------------------------------
class ISyntaxHighlightProvider {
 public:
  virtual ~ISyntaxHighlightProvider() = default;

  // 为 document 创建高亮器；返回对象生命周期由调用方管理（parent 挂编辑器），
  // 编辑器可随时销毁重建（主题切换）。
  virtual QSyntaxHighlighter* createHighlighter(QTextDocument* document) = 0;
};

// ---------------------------------------------------------------------------
// ICompletionProvider：自动补全能力（无状态查询，可并发聚合）。
// ---------------------------------------------------------------------------
class ICompletionProvider {
 public:
  virtual ~ICompletionProvider() = default;

  virtual QVector<CompletionCandidate> complete(const CompletionRequest& request) = 0;
};

}  // namespace alg::editor

// Qt 元对象接口声明（qobject_cast 跨 DLL 边界的依据）。
Q_DECLARE_INTERFACE(alg::editor::IEditorPlugin, "org.algoide.EditorPlugin/1.0")
Q_DECLARE_INTERFACE(alg::editor::ISyntaxHighlightProvider,
                    "org.algoide.EditorPlugin.SyntaxHighlight/1.0")
Q_DECLARE_INTERFACE(alg::editor::ICompletionProvider,
                    "org.algoide.EditorPlugin.Completion/1.0")

Q_DECLARE_METATYPE(alg::editor::CompletionCandidate)
