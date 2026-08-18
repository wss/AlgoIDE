#pragma once

#include <QColor>
#include <QObject>
#include <QString>

// QML 提交面板 ↔ C++：状态/错误/详情文案；历史行点击。

namespace alg {

class SubmitPanelBridge : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)
  Q_PROPERTY(QColor statusColor READ statusColor NOTIFY statusChanged)
  Q_PROPERTY(bool errorVisible READ errorVisible NOTIFY errorChanged)
  Q_PROPERTY(QString errorText READ errorText NOTIFY errorChanged)
  Q_PROPERTY(QString detailText READ detailText NOTIFY detailChanged)
  Q_PROPERTY(bool autoTestEnabled READ autoTestEnabled WRITE setAutoTestEnabled NOTIFY
                 autoTestChanged)
  Q_PROPERTY(bool submitEnabled READ submitEnabled NOTIFY submitChromeChanged)
  Q_PROPERTY(QString submitLabel READ submitLabel NOTIFY submitChromeChanged)

 public:
  explicit SubmitPanelBridge(QObject* parent = nullptr) : QObject(parent) {}

  QString statusText() const { return statusText_; }
  QColor statusColor() const { return statusColor_; }
  void setStatus(const QString& text, const QColor& color) {
    if (statusText_ == text && statusColor_ == color) return;
    statusText_ = text;
    statusColor_ = color;
    emit statusChanged();
  }

  bool errorVisible() const { return errorVisible_; }
  QString errorText() const { return errorText_; }
  void setError(bool visible, const QString& text = {}) {
    if (errorVisible_ == visible && errorText_ == text) return;
    errorVisible_ = visible;
    errorText_ = text;
    emit errorChanged();
  }

  QString detailText() const { return detailText_; }
  void setDetailText(const QString& text) {
    if (detailText_ == text) return;
    detailText_ = text;
    emit detailChanged();
  }

  bool autoTestEnabled() const { return autoTestEnabled_; }
  void setAutoTestEnabled(bool on) {
    if (autoTestEnabled_ == on) return;
    autoTestEnabled_ = on;
    emit autoTestChanged();
  }

  bool submitEnabled() const { return submitEnabled_; }
  QString submitLabel() const { return submitLabel_; }
  void setSubmitChrome(bool enabled, const QString& label) {
    if (submitEnabled_ == enabled && submitLabel_ == label) return;
    submitEnabled_ = enabled;
    submitLabel_ = label;
    emit submitChromeChanged();
  }

  Q_INVOKABLE void activateHistory(int recordId) {
    if (recordId > 0) emit historyActivated(recordId);
  }
  Q_INVOKABLE void requestSubmit() { emit submitRequested(autoTestEnabled_); }

 signals:
  void statusChanged();
  void errorChanged();
  void detailChanged();
  void autoTestChanged();
  void submitChromeChanged();
  void historyActivated(int recordId);
  void submitRequested(bool runLocalTestFirst);

 private:
  QString statusText_;
  QColor statusColor_;
  bool errorVisible_ = false;
  QString errorText_;
  QString detailText_;
  bool autoTestEnabled_ = true;
  bool submitEnabled_ = true;
  QString submitLabel_ = QStringLiteral("提交");
};

}  // namespace alg
