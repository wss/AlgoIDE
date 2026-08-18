#include "ui/about_model.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QStringConverter>
#include <QTextStream>

namespace alg {

AboutModel::AboutModel(const QString& version, QObject* parent)
    : QObject(parent),
      title_(QStringLiteral("AlgoIDE")),
      version_(version),
      tagline_(QStringLiteral("安装即用的算法练习 IDE。")),
      licenseLine_(QStringLiteral("许可证：GNU GPL-3.0")),
      uiLine_(QStringLiteral("界面：Qt 6.8 LTS")),
      noteLine_(QStringLiteral(
          "用户代码由内置 MinGW-w64 在本机编译，提交仍只上传题解源码。")) {
  loadLicenseText();
}

void AboutModel::setCurrentTab(int tab) {
  const int clamped = tab < 0 ? 0 : (tab > 1 ? 1 : tab);
  if (currentTab_ == clamped) return;
  currentTab_ = clamped;
  emit currentTabChanged();
}

void AboutModel::loadLicenseText() {
  const QString path =
      QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("LICENSE"));
  QFile file(path);
  if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);
    licenseText_ = in.readAll();
    if (!licenseText_.trimmed().isEmpty()) {
      emit licenseTextChanged();
      return;
    }
  }
  licenseText_ = QStringLiteral(
      "未能加载 LICENSE 文件。\n\n"
      "AlgoIDE 以 GNU General Public License v3.0（GPL-3.0）发布。\n"
      "请确认安装目录中存在 LICENSE 全文。");
  emit licenseTextChanged();
}

}  // namespace alg
