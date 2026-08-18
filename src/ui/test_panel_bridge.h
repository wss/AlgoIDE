#pragma once

#include <QColor>
#include <QObject>
#include <QString>

// QML 测试面板 ↔ C++：选中行、总结/详情文案、双击编辑。

namespace alg {

class TestPanelBridge : public QObject {
  Q_OBJECT
  Q_PROPERTY(int selectedRow READ selectedRow WRITE setSelectedRow NOTIFY selectedRowChanged)
  Q_PROPERTY(QString summaryText READ summaryText NOTIFY summaryChanged)
  Q_PROPERTY(QColor summaryColor READ summaryColor NOTIFY summaryChanged)
  Q_PROPERTY(QString detailStatusText READ detailStatusText NOTIFY detailChanged)
  Q_PROPERTY(QColor detailStatusColor READ detailStatusColor NOTIFY detailChanged)
  Q_PROPERTY(QString inputText READ inputText NOTIFY detailChanged)
  Q_PROPERTY(QString expectedText READ expectedText NOTIFY detailChanged)
  Q_PROPERTY(QString actualText READ actualText NOTIFY detailChanged)
  Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectedRowChanged)
  Q_PROPERTY(QString toggleLabel READ toggleLabel NOTIFY selectionChromeChanged)

 public:
  explicit TestPanelBridge(QObject* parent = nullptr) : QObject(parent) {}

  int selectedRow() const { return selectedRow_; }
  void setSelectedRow(int row) {
    if (selectedRow_ == row) return;
    selectedRow_ = row;
    emit selectedRowChanged();
  }

  bool hasSelection() const { return selectedRow_ >= 0; }
  QString toggleLabel() const { return toggleLabel_; }
  void setToggleLabel(const QString& label) {
    if (toggleLabel_ == label) return;
    toggleLabel_ = label;
    emit selectionChromeChanged();
  }

  QString summaryText() const { return summaryText_; }
  QColor summaryColor() const { return summaryColor_; }
  void setSummary(const QString& text, const QColor& color) {
    if (summaryText_ == text && summaryColor_ == color) return;
    summaryText_ = text;
    summaryColor_ = color;
    emit summaryChanged();
  }

  QString detailStatusText() const { return detailStatusText_; }
  QColor detailStatusColor() const { return detailStatusColor_; }
  QString inputText() const { return inputText_; }
  QString expectedText() const { return expectedText_; }
  QString actualText() const { return actualText_; }

  void setDetail(const QString& statusText, const QColor& statusColor, const QString& input,
                 const QString& expected, const QString& actual) {
    if (detailStatusText_ == statusText && detailStatusColor_ == statusColor &&
        inputText_ == input && expectedText_ == expected && actualText_ == actual)
      return;
    detailStatusText_ = statusText;
    detailStatusColor_ = statusColor;
    inputText_ = input;
    expectedText_ = expected;
    actualText_ = actual;
    emit detailChanged();
  }

  Q_INVOKABLE void requestEdit() { emit editRequested(); }
  Q_INVOKABLE void requestRun() { emit runRequested(); }
  Q_INVOKABLE void requestAdd() { emit addRequested(); }
  Q_INVOKABLE void requestDelete() { emit deleteRequested(); }
  Q_INVOKABLE void requestToggle() { emit toggleRequested(); }

 signals:
  void selectedRowChanged();
  void selectionChromeChanged();
  void summaryChanged();
  void detailChanged();
  void editRequested();
  void runRequested();
  void addRequested();
  void deleteRequested();
  void toggleRequested();

 private:
  int selectedRow_ = -1;
  QString toggleLabel_ = QStringLiteral("启用/停用");
  QString summaryText_;
  QColor summaryColor_;
  QString detailStatusText_;
  QColor detailStatusColor_;
  QString inputText_;
  QString expectedText_;
  QString actualText_;
};

}  // namespace alg
