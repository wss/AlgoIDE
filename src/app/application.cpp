#include "app/application.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>

#include "infra/log_service.h"
#include "ui/main_window.h"

int Application::run(int argc, char* argv[]) {
  QApplication app(argc, argv);
  QApplication::setApplicationName("AlgoIDE");
  QApplication::setApplicationVersion("0.1.0");
  QApplication::setOrganizationName("AlgoIDE");

  QCommandLineParser parser;
  parser.setApplicationDescription(
      "AlgoIDE — 安装即用的算法练习 IDE（V0.1 MVP）");
  parser.addHelpOption();
  parser.addVersionOption();
  parser.process(app);

  LogService::init(QDir(app.applicationDirPath()).filePath("logs"));

  MainWindow window;
  window.show();
  return app.exec();
}
