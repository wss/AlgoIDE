#pragma once

#include <QDialog>

class QLabel;
class QPushButton;
class QTextEdit;

namespace alg {

// 登录对话框（TDD 7.1 / 6.12.3）：浏览器导入（通道 A）与手动粘贴（通道 B）。
// 不直接持有核心服务：只发请求信号，Application 负责接 SessionImport。
class SessionDialog : public QDialog {
  Q_OBJECT

 public:
  explicit SessionDialog(QWidget* parent = nullptr);

  void onImportFinished(bool ok, const QString& error);

 signals:
  void browserImportRequested();
  void rawImportRequested(const QString& rawCookie);
  void cancelRequested();
  void openSiteRequested();

 private:
  void setImporting(bool importing);

  QTextEdit* cookieEdit_ = nullptr;
  QLabel* statusLabel_ = nullptr;
  QPushButton* browserButton_ = nullptr;
  QPushButton* importButton_ = nullptr;
  bool importing_ = false;
};

}  // namespace alg
