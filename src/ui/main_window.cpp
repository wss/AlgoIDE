#include "ui/main_window.h"

#include <QStatusBar>

#include "infra/log_service.h"

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
  setWindowTitle(tr("AlgoIDE"));
  resize(1200, 800);

  statusBar()->showMessage(tr("Ready — C++17 | MinGW"));
  LOG_INFO("MainWindow created");
}
