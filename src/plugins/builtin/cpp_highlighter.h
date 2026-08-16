#pragma once

#include <QSyntaxHighlighter>

class QTextDocument;

namespace alg::editor {

// C++ 语法高亮器核心（TDD 6.13 内置插件核心逻辑，无 QObject 插件壳依赖，可独立单测）：
// 关键字 / 类型 / 函数 / 字符串 / 字符 / 数字 / 常量 / 注释（含跨行）/ 预处理器。
// 颜色取自 theme 调色板（dark/light 双套），reloadColors() 后 rehighlight 即完成主题刷新。
class CppHighlighter : public QSyntaxHighlighter {
  Q_OBJECT

 public:
  explicit CppHighlighter(QTextDocument* document);

 public slots:
  // 重新读取主题调色板（主题切换时由编辑器经 QMetaObject::invokeMethod 调用，
  // 因此必须注册进元对象系统——声明为 slot 后 indexOfMethod/invokeMethod 才能命中）。
  void reloadColors();

 protected:
  void highlightBlock(const QString& text) override;

 private:
  struct Colors {
    QColor keyword;
    QColor type;
    QColor function;
    QColor string;
    QColor number;
    QColor comment;
    QColor preprocessor;
    QColor constant;
  };

  Colors loadColors() const;
  void highlightPreprocessorLine(const QString& text);
  void highlightNormalLine(const QString& text);

  Colors colors_;
};

}  // namespace alg::editor
