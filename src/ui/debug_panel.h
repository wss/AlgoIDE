#pragma once

#include <QWidget>

#include "core/debugger_service.h"

class QQuickWidget;

namespace alg {

class DebugPanelBridge;
class DebugStackModel;
class DebugVarModel;
class QmlTheme;

class DebugPanel : public QWidget {
  Q_OBJECT

 public:
  explicit DebugPanel(QWidget* parent = nullptr);
  ~DebugPanel() override;

  void setState(DebugState state);
  void setStack(const QVector<DebugFrame>& frames);
  void setLocals(const QVector<DebugVar>& vars);
  void setWatches(const QVector<DebugVar>& vars);
  void setStatusText(const QString& text);
  void refreshTheme();

 signals:
  void startRequested();
  void continueRequested();
  void pauseRequested();
  void stopRequested();
  void stepOverRequested();
  void stepIntoRequested();
  void stepOutRequested();
  void frameSelected(int level);
  void watchAdded(QString expr);
  void watchRemoved(int index);

 protected:
  void showEvent(QShowEvent* event) override;

 private:
  void refreshButtons(DebugState state);
  void setupQuickView();

  QQuickWidget* quickView_ = nullptr;
  DebugPanelBridge* debugBridge_ = nullptr;
  DebugStackModel* stackModel_ = nullptr;
  DebugVarModel* localsModel_ = nullptr;
  DebugVarModel* watchModel_ = nullptr;
  QmlTheme* qmlTheme_ = nullptr;
};

}  // namespace alg
