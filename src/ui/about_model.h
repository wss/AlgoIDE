#pragma once

#include <QObject>
#include <QString>

namespace alg {

// 关于对话框数据（P3）：简介字段 + LICENSE 全文（窗口内滚动展示）。
class AboutModel : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString title READ title CONSTANT)
  Q_PROPERTY(QString version READ version CONSTANT)
  Q_PROPERTY(QString tagline READ tagline CONSTANT)
  Q_PROPERTY(QString licenseLine READ licenseLine CONSTANT)
  Q_PROPERTY(QString uiLine READ uiLine CONSTANT)
  Q_PROPERTY(QString noteLine READ noteLine CONSTANT)
  Q_PROPERTY(QString licenseText READ licenseText NOTIFY licenseTextChanged)
  Q_PROPERTY(int currentTab READ currentTab WRITE setCurrentTab NOTIFY currentTabChanged)

 public:
  explicit AboutModel(const QString& version, QObject* parent = nullptr);

  QString title() const { return title_; }
  QString version() const { return version_; }
  QString tagline() const { return tagline_; }
  QString licenseLine() const { return licenseLine_; }
  QString uiLine() const { return uiLine_; }
  QString noteLine() const { return noteLine_; }
  QString licenseText() const { return licenseText_; }

  int currentTab() const { return currentTab_; }
  void setCurrentTab(int tab);

  // 从 exe 旁 LICENSE 加载；失败则填入简短说明。
  void loadLicenseText();

 signals:
  void licenseTextChanged();
  void currentTabChanged();

 private:
  QString title_;
  QString version_;
  QString tagline_;
  QString licenseLine_;
  QString uiLine_;
  QString noteLine_;
  QString licenseText_;
  int currentTab_ = 0;
};

}  // namespace alg
