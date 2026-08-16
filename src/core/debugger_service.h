#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <QVector>

#include "core/gdb_mi.h"

#include <functional>

namespace alg {

class GdbMiSession;
class ToolchainManager;

enum class DebugState { Idle, Starting, Running, Stopped };

class DebuggerService : public QObject {
  Q_OBJECT

 public:
  explicit DebuggerService(ToolchainManager* toolchain, QObject* parent = nullptr);

  DebugState state() const { return state_; }
  void start(const QString& workspaceDir, const QString& exePath, const QSet<int>& lines,
             const QByteArray& stdinData = {});
  void stop();
  void cont();
  void pause();
  void stepOver();
  void stepInto();
  void stepOut();
  void selectFrame(int level);
  void addWatch(const QString& expr);
  void removeWatch(int index);
  QVector<QString> watches() const { return watches_; }

 signals:
  void stateChanged(alg::DebugState state);
  void stoppedAt(QString file, int line, QString reason);
  void stackChanged(QVector<alg::DebugFrame> frames);
  void localsChanged(QVector<alg::DebugVar> vars);
  void watchesChanged(QVector<alg::DebugVar> vars);
  void failed(QString message);
  void sessionEnded();
  void inferiorOutput(QString text);

 private:
  void setState(DebugState s);
  void onGdbReady();
  void insertBreaksThenRun();
  void execRun();
  void onStopped(const QString& raw);
  void refreshStoppedViews();
  void evalWatches();
  void evalExpr(const QString& expr, int gen, std::function<void(bool ok, QString value)> done);
  void enrichValue(const QString& expr, const QString& raw, int gen,
                   std::function<void(QString pretty)> done);
  void emitPrettyVars(QVector<DebugVar> vars, bool asWatches);
  void fetchIndexed(const QString& indexedFmt, int total, int gen,
                    std::function<void(QString pretty)> done);
  void fetchByIterator(const QString& wrapped, int totalHint, int gen,
                       std::function<void(QString pretty)> done);
  void walkListNode(const QString& expr, int gen, std::function<void(QString pretty)> done);
  void fetchHashMap(const QString& wrapped, int gen, std::function<void(QString pretty)> done);
  QString stdcxxPrintersDir() const;
  bool guard();

  ToolchainManager* toolchain_ = nullptr;
  GdbMiSession* session_ = nullptr;
  DebugState state_ = DebugState::Idle;
  int generation_ = 0;
  QString workspaceDir_;
  QByteArray stdinData_;
  QSet<int> pendingBreaks_;
  int breaksLeft_ = 0;
  QVector<QString> watches_;
};

}  // namespace alg
