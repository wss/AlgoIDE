#pragma once

#include <QWidget>

class QQuickWidget;
class QTimer;

namespace alg {

class LogLineModel;
class LogPanelBridge;
class QmlTheme;

// 日志面板（TDD 7.1 底部 Log 标签页）：C++ 增量 tail 日志文件，
// QML ListView 着色展示，跟随滚动，支持暂停/清空显示（P2a）。
class LogPanel : public QWidget {
  Q_OBJECT

 public:
  explicit LogPanel(QWidget* parent = nullptr);
  ~LogPanel() override;

  // 追加系统信息（插件加载结果等），时间戳由调用方提供
  void appendSystemInfo(const QStringList& lines);
  // 主题切换：按行内容重取 level 颜色（M16 全组件刷新）
  void refreshTheme();

 protected:
  void showEvent(QShowEvent* event) override;

 private:
  void setupQuickView();
  void pollFile();
  void readNewLines();
  void jumpToFileEnd();

  QQuickWidget* quickView_ = nullptr;
  LogLineModel* logModel_ = nullptr;
  LogPanelBridge* logBridge_ = nullptr;
  QmlTheme* qmlTheme_ = nullptr;
  QTimer* pollTimer_ = nullptr;
  qint64 offset_ = 0;
};

}  // namespace alg
