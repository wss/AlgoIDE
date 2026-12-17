#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>

class QProcess;

namespace alg {

// 长驻 gdb --interpreter=mi2 会话（交互式，不用一次性 ProcessEngine）。
class GdbMiSession : public QObject {
  Q_OBJECT

 public:
  explicit GdbMiSession(QObject* parent = nullptr);
  ~GdbMiSession() override;

  bool isRunning() const;
  // WinLibs 内置 Python 的根目录；仅用于 GDB 子进程环境，不改全局 Python 配置。
  static QString bundledPythonHome(const QString& gdbPath);
  void start(const QString& gdbPath, const QString& exePath, const QString& workingDir);
  void stop();
  void send(const QString& command, std::function<void(bool ok, QString payload)> done = {});
  void interrupt();

 signals:
  void ready();
  void stopped(QString rawLine);
  void gdbExited(int code);
  void consoleOutput(QString text);
  void targetOutput(QString text);
  void failed(QString message);

 private:
  void onReadyRead();

  QProcess* process_ = nullptr;
  QByteArray buffer_;
  bool gdbReady_ = false;
  int nextToken_ = 1;
  struct Pending {
    int token = 0;
    std::function<void(bool, QString)> done;
  };
  QList<Pending> pending_;
};

}  // namespace alg
