#pragma once

#include <QMetaType>
#include <QString>
#include <QVector>

namespace alg {

struct DebugFrame {
  int level = 0;
  QString func;
  QString file;
  int line = -1;
};

struct DebugVar {
  QString name;
  QString value;
};

struct MiStopped {
  QString reason;
  QString file;
  QString func;
  int line = -1;
};

// GDB/MI 文本解析（无进程依赖，供单测与会话共用）。
QString miUnquote(const QString& quoted);
QString miField(const QString& blob, const QString& key);
QVector<DebugFrame> parseMiStack(const QString& payload);
QVector<DebugVar> parseMiVariables(const QString& payload);
QString parseMiStream(const QString& line);
bool parseMiStopped(const QString& line, MiStopped* out);
bool isMiPrompt(const QString& line);
bool parseMiResultClass(const QString& line, QString* cls, QString* payload);

}  // namespace alg

Q_DECLARE_METATYPE(alg::DebugFrame)
Q_DECLARE_METATYPE(alg::DebugVar)
