#include "core/gdb_mi_session.h"

#include <QProcess>

#include "core/gdb_mi.h"
#include "infra/log_service.h"

namespace alg {

GdbMiSession::GdbMiSession(QObject* parent) : QObject(parent) {}

GdbMiSession::~GdbMiSession() {
  stop();
}

bool GdbMiSession::isRunning() const {
  return process_ && process_->state() != QProcess::NotRunning;
}

void GdbMiSession::start(const QString& gdbPath, const QString& exePath,
                         const QString& workingDir) {
  stop();
  process_ = new QProcess(this);
  process_->setWorkingDirectory(workingDir);
  process_->setProcessChannelMode(QProcess::MergedChannels);
  connect(process_, &QProcess::readyRead, this, &GdbMiSession::onReadyRead);
  connect(process_, &QProcess::finished, this, [this](int code) {
    gdbReady_ = false;
    emit gdbExited(code);
  });
  connect(process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
    if (process_ && process_->state() == QProcess::NotRunning)
      emit failed(process_->errorString());
  });
  process_->start(gdbPath, {QStringLiteral("--interpreter=mi2"), QStringLiteral("--quiet"),
                            QStringLiteral("--nx"), QStringLiteral("--args"), exePath});
  if (!process_->waitForStarted(8000)) {
    emit failed(process_->errorString().isEmpty() ? QStringLiteral("无法启动 gdb")
                                                  : process_->errorString());
    stop();
  }
}

void GdbMiSession::stop() {
  pending_.clear();
  gdbReady_ = false;
  buffer_.clear();
  if (!process_) return;
  if (process_->state() != QProcess::NotRunning) {
    process_->write("-gdb-exit\n");
    process_->waitForFinished(1500);
    if (process_->state() != QProcess::NotRunning) process_->kill();
  }
  process_->deleteLater();
  process_ = nullptr;
}

void GdbMiSession::send(const QString& command, std::function<void(bool, QString)> done) {
  if (!process_ || process_->state() == QProcess::NotRunning) {
    if (done) done(false, QStringLiteral("gdb 未运行"));
    return;
  }
  const int token = nextToken_++;
  pending_.push_back(Pending{token, std::move(done)});
  const QByteArray line = QByteArray::number(token) + command.toUtf8() + '\n';
  process_->write(line);
}

void GdbMiSession::interrupt() {
  if (!process_ || process_->state() == QProcess::NotRunning) return;
#ifdef Q_OS_WIN
  process_->write("-exec-interrupt\n");
#else
  process_->write("-exec-interrupt\n");
#endif
}

void GdbMiSession::onReadyRead() {
  if (!process_) return;
  buffer_ += process_->readAll();
  while (true) {
    const int nl = buffer_.indexOf('\n');
    if (nl < 0) break;
    QString line = QString::fromUtf8(buffer_.left(nl)).trimmed();
    buffer_.remove(0, nl + 1);
    if (line.endsWith(QLatin1Char('\r'))) line.chop(1);
    if (line.isEmpty()) continue;
    if (isMiPrompt(line)) {
      if (!gdbReady_) {
        gdbReady_ = true;
        emit ready();
      }
      continue;
    }
    if (line.startsWith(QLatin1Char('~')) || line.startsWith(QLatin1Char('&'))) {
      emit consoleOutput(parseMiStream(line));
      continue;
    }
    if (line.startsWith(QLatin1Char('@'))) {
      emit targetOutput(parseMiStream(line));
      continue;
    }
    MiStopped st;
    if (parseMiStopped(line, &st)) {
      emit stopped(line);
      continue;
    }
    QString cls;
    QString payload;
    if (!parseMiResultClass(line, &cls, &payload)) continue;
    int token = 0;
    const int caret = line.indexOf(QLatin1Char('^'));
    if (caret > 0) token = line.left(caret).toInt();
    for (int i = 0; i < pending_.size(); ++i) {
      if (pending_[i].token != token && token != 0) continue;
      if (token == 0 && pending_[i].token != 0 && i != 0) continue;
      auto cb = pending_[i].done;
      pending_.removeAt(i);
      if (cb) cb(cls == QLatin1String("done") || cls == QLatin1String("running"), payload);
      break;
    }
  }
}

}  // namespace alg
