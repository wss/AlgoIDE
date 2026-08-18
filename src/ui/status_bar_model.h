#pragma once

#include <QObject>
#include <QString>

namespace alg {

class StatusBarModel : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString readyText READ readyText NOTIFY changed)
  Q_PROPERTY(QString readyColor READ readyColor NOTIFY changed)
  Q_PROPERTY(QString cursorText READ cursorText NOTIFY changed)
  Q_PROPERTY(QString standardText READ standardText NOTIFY changed)
  Q_PROPERTY(QString encodingText READ encodingText NOTIFY changed)
  Q_PROPERTY(QString sessionText READ sessionText NOTIFY changed)
  Q_PROPERTY(QString toolchainText READ toolchainText NOTIFY changed)
  Q_PROPERTY(QString networkText READ networkText NOTIFY changed)
  Q_PROPERTY(bool networkVisible READ networkVisible NOTIFY changed)

 public:
  explicit StatusBarModel(QObject* parent = nullptr) : QObject(parent) {}

  QString readyText() const { return readyText_; }
  QString readyColor() const { return readyColor_; }
  QString cursorText() const { return cursorText_; }
  QString standardText() const { return standardText_; }
  QString encodingText() const { return encodingText_; }
  QString sessionText() const { return sessionText_; }
  QString toolchainText() const { return toolchainText_; }
  QString networkText() const { return networkText_; }
  bool networkVisible() const { return networkVisible_; }

  void setReady(const QString& text, const QString& colorHex) {
    if (readyText_ == text && readyColor_ == colorHex) return;
    readyText_ = text;
    readyColor_ = colorHex;
    emit changed();
  }
  void setCursorText(const QString& t) {
    if (cursorText_ == t) return;
    cursorText_ = t;
    emit changed();
  }
  void setStandardText(const QString& t) {
    if (standardText_ == t) return;
    standardText_ = t;
    emit changed();
  }
  void setEncodingText(const QString& t) {
    if (encodingText_ == t) return;
    encodingText_ = t;
    emit changed();
  }
  void setSessionText(const QString& t) {
    if (sessionText_ == t) return;
    sessionText_ = t;
    emit changed();
  }
  void setToolchainText(const QString& t) {
    if (toolchainText_ == t) return;
    toolchainText_ = t;
    emit changed();
  }
  void setNetwork(const QString& t, bool visible) {
    if (networkText_ == t && networkVisible_ == visible) return;
    networkText_ = t;
    networkVisible_ = visible;
    emit changed();
  }

 signals:
  void changed();

 private:
  QString readyText_ = QStringLiteral("● 就绪");
  QString readyColor_;
  QString cursorText_ = QStringLiteral("行 1, 列 1");
  QString standardText_ = QStringLiteral("C++17");
  QString encodingText_ = QStringLiteral("UTF-8");
  QString sessionText_ = QStringLiteral("未登录");
  QString toolchainText_ = QStringLiteral("工具链：检测中…");
  QString networkText_;
  bool networkVisible_ = false;
};

}  // namespace alg
