#pragma once

#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;

namespace alg {

// 编辑器查找/替换条（PRD 8.2 / TDD 7.1 增强）：
// 嵌入编辑器面板底部（默认隐藏，Ctrl+F / Ctrl+H 打开），
// Esc 关闭；Enter = 下一个、Shift+Enter = 上一个。
// 查找/替换执行由 CodeEditorView 完成，本类只收集输入并发信号。
class FindBar : public QWidget {
  Q_OBJECT

 public:
  explicit FindBar(QWidget* parent = nullptr);

  // replaceMode=true 时显示替换输入框与替换按钮
  void open(bool replaceMode);
  void close();
  // 匹配计数展示："3 / 12"
  void setMatchStatus(int current, int total);

 signals:
  void findRequested(const QString& text, bool caseSensitive, bool wholeWord, bool forward);
  void replaceCurrentRequested(const QString& text, const QString& replacement,
                               bool caseSensitive, bool wholeWord);
  void replaceAllRequested(const QString& text, const QString& replacement, bool caseSensitive,
                           bool wholeWord);
  void closeRequested();

 protected:
  void keyPressEvent(QKeyEvent* event) override;

 private:
  QLineEdit* findEdit_ = nullptr;
  QLineEdit* replaceEdit_ = nullptr;
  QCheckBox* caseCheck_ = nullptr;
  QCheckBox* wholeWordCheck_ = nullptr;
  QLabel* statusLabel_ = nullptr;
  QPushButton* prevButton_ = nullptr;
  QPushButton* nextButton_ = nullptr;
  QPushButton* replaceButton_ = nullptr;
  QPushButton* replaceAllButton_ = nullptr;
  QPushButton* closeButton_ = nullptr;
};

}  // namespace alg
