#pragma once

#include <QObject>
#include <QString>

namespace alg {

class DebugPanelBridge : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)
  Q_PROPERTY(bool startEnabled READ startEnabled NOTIFY buttonsChanged)
  Q_PROPERTY(bool continueEnabled READ continueEnabled NOTIFY buttonsChanged)
  Q_PROPERTY(bool pauseEnabled READ pauseEnabled NOTIFY buttonsChanged)
  Q_PROPERTY(bool stopEnabled READ stopEnabled NOTIFY buttonsChanged)
  Q_PROPERTY(bool stepEnabled READ stepEnabled NOTIFY buttonsChanged)
  Q_PROPERTY(QString watchDraft READ watchDraft WRITE setWatchDraft NOTIFY watchDraftChanged)

 public:
  explicit DebugPanelBridge(QObject* parent = nullptr) : QObject(parent) {}

  QString statusText() const { return statusText_; }
  void setStatusText(const QString& t) {
    if (statusText_ == t) return;
    statusText_ = t;
    emit statusChanged();
  }

  bool startEnabled() const { return startEnabled_; }
  bool continueEnabled() const { return continueEnabled_; }
  bool pauseEnabled() const { return pauseEnabled_; }
  bool stopEnabled() const { return stopEnabled_; }
  bool stepEnabled() const { return stepEnabled_; }

  void setButtons(bool start, bool cont, bool pause, bool stop, bool step) {
    if (startEnabled_ == start && continueEnabled_ == cont && pauseEnabled_ == pause &&
        stopEnabled_ == stop && stepEnabled_ == step)
      return;
    startEnabled_ = start;
    continueEnabled_ = cont;
    pauseEnabled_ = pause;
    stopEnabled_ = stop;
    stepEnabled_ = step;
    emit buttonsChanged();
  }

  QString watchDraft() const { return watchDraft_; }
  void setWatchDraft(const QString& t) {
    if (watchDraft_ == t) return;
    watchDraft_ = t;
    emit watchDraftChanged();
  }

  Q_INVOKABLE void start() { emit startRequested(); }
  Q_INVOKABLE void cont() { emit continueRequested(); }
  Q_INVOKABLE void pause() { emit pauseRequested(); }
  Q_INVOKABLE void stop() { emit stopRequested(); }
  Q_INVOKABLE void stepOver() { emit stepOverRequested(); }
  Q_INVOKABLE void stepInto() { emit stepIntoRequested(); }
  Q_INVOKABLE void stepOut() { emit stepOutRequested(); }
  Q_INVOKABLE void selectFrame(int level) { emit frameSelected(level); }
  Q_INVOKABLE void addWatch() {
    emit watchAdded(watchDraft_);
    setWatchDraft({});
  }
  Q_INVOKABLE void removeWatch(int index) { emit watchRemoved(index); }

 signals:
  void statusChanged();
  void buttonsChanged();
  void watchDraftChanged();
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
  QString statusText_;
  QString watchDraft_;
  bool startEnabled_ = true;
  bool continueEnabled_ = false;
  bool pauseEnabled_ = false;
  bool stopEnabled_ = false;
  bool stepEnabled_ = false;
};

}  // namespace alg
