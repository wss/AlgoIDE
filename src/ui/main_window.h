#pragma once

#include <QMainWindow>

// 主窗口（TDD 7.1）：M0 阶段仅提供骨架，M1 起挂载
// ProblemsPanel / CodeEditorView / ProblemDetailPanel / 底部标签页。
class MainWindow : public QMainWindow {
  Q_OBJECT

 public:
  explicit MainWindow(QWidget* parent = nullptr);
};
