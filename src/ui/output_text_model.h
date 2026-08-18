#pragma once

#include <QObject>
#include <QString>

// 底栏输出/编译只读文本 → QML（P2a）。setText 整页替换；appendText 调试 stdout 追加。

namespace alg {

class OutputTextModel : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString text READ text NOTIFY textChanged)
  Q_PROPERTY(QString placeholder READ placeholder CONSTANT)

 public:
  explicit OutputTextModel(QString placeholder, QObject* parent = nullptr);

  QString text() const { return text_; }
  QString placeholder() const { return placeholder_; }

  void setText(const QString& text);
  void appendText(const QString& text);

 signals:
  void textChanged();
  void replaced();
  void appended();

 private:
  QString text_;
  QString placeholder_;
};

}  // namespace alg
