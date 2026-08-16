#pragma once

#include <QWidget>

#include "core/debugger_service.h"

class QLabel;
class QLineEdit;
class QListView;
class QPushButton;

namespace alg {

class DebugStackModel;
class DebugVarModel;

class DebugPanel : public QWidget {
  Q_OBJECT

 public:
  explicit DebugPanel(QWidget* parent = nullptr);

  void setState(DebugState state);
  void setStack(const QVector<DebugFrame>& frames);
  void setLocals(const QVector<DebugVar>& vars);
  void setWatches(const QVector<DebugVar>& vars);
  void setStatusText(const QString& text);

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

 private:
  void refreshButtons(DebugState state);

  QLabel* status_ = nullptr;
  QPushButton* startBtn_ = nullptr;
  QPushButton* contBtn_ = nullptr;
  QPushButton* pauseBtn_ = nullptr;
  QPushButton* stopBtn_ = nullptr;
  QPushButton* overBtn_ = nullptr;
  QPushButton* intoBtn_ = nullptr;
  QPushButton* outBtn_ = nullptr;
  QListView* stackView_ = nullptr;
  QListView* localsView_ = nullptr;
  QListView* watchView_ = nullptr;
  QLineEdit* watchEdit_ = nullptr;
  DebugStackModel* stackModel_ = nullptr;
  DebugVarModel* localsModel_ = nullptr;
  DebugVarModel* watchModel_ = nullptr;
};

}  // namespace alg
