#include <QCommandLineParser>
#include <QCoreApplication>
#include <QTextStream>
#include <QTimer>

#ifdef Q_OS_WIN
#include <fcntl.h>
#include <io.h>
#endif

// 测试辅助子进程：供 ProcessEngine 单测使用。
//   --echo      把 stdin 原样回显到 stdout（默认行为）
//   --fail      以退出码 3 退出
//   --sleep N   睡眠 N 毫秒后退出（测超时杀进程树）
int main(int argc, char* argv[]) {
#ifdef Q_OS_WIN
  _setmode(_fileno(stdin), _O_BINARY);
  _setmode(_fileno(stdout), _O_BINARY);
#endif
  QCoreApplication app(argc, argv);
  QCommandLineParser parser;
  parser.addOption({"echo", "echo stdin to stdout"});
  parser.addOption({"fail", "exit with code 3"});
  parser.addOption({"print-path", "print child process PATH"});
  parser.addOption({"sleep", "sleep N ms", "ms"});
  parser.process(app);

  QTextStream out(stdout);
  if (parser.isSet("echo")) {
    QTextStream in(stdin);
    out << in.readAll();
    out.flush();
    return 0;
  }
  if (parser.isSet("fail")) return 3;
  if (parser.isSet("print-path")) {
    out << qgetenv("PATH");
    out.flush();
    return 0;
  }
  if (parser.isSet("sleep")) {
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &app, &QCoreApplication::quit);
    timer.start(parser.value("sleep").toInt());
    return app.exec();
  }
  QTextStream in(stdin);
  out << in.readAll();
  out.flush();
  return 0;
}
