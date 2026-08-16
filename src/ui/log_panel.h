#pragma once

#include <QWidget>

class QPlainTextEdit;
class QPushButton;
class QTimer;

namespace alg {

// 日志面板（TDD 7.1 底部 Log 标签页）：增量 tail 滚动日志文件
// （logs/algoide.log），ERROR/WARN 行着色，跟随滚动，支持暂停/清空显示。
class LogPanel : public QWidget {
  Q_OBJECT

 public:
  explicit LogPanel(QWidget* parent = nullptr);

  // 追加系统信息（插件加载结果等），时间戳由调用方提供
  void appendSystemInfo(const QStringList& lines);
  // 主题切换：按行内容重取 level 颜色（M16 全组件刷新）
  void refreshTheme();

 private:
  void pollFile();
  void readNewLines();
  void appendLine(const QString& line);

  QPlainTextEdit* view_ = nullptr;
  QPushButton* followButton_ = nullptr;
  QPushButton* clearButton_ = nullptr;
  QTimer* pollTimer_ = nullptr;
  qint64 offset_ = 0;
  bool follow_ = true;
};

}  // namespace alg
