#include "app/application.h"

#include <QCoreApplication>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#ifdef QT_DEBUG
// 开发模式（Debug 构建）：把日志接到可见控制台。
// 已有父控制台则挂接，否则分配新窗口。输出码页设为 UTF-8，避免中文乱码。
static void attachDevConsole() {
#ifdef Q_OS_WIN
  // 仅从已有父控制台挂接；双击/安装器启动时不分配新控制台窗口。
  if (AttachConsole(ATTACH_PARENT_PROCESS)) {
    FILE* fp = nullptr;
    freopen_s(&fp, "CONOUT$", "w", stdout);
    freopen_s(&fp, "CONOUT$", "w", stderr);
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (out && out != INVALID_HANDLE_VALUE) {
      DWORD mode = 0;
      if (GetConsoleMode(out, &mode))
        SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
  }
#else
  Q_UNUSED(0);
#endif
}
#endif

int main(int argc, char* argv[]) {
#ifdef QT_DEBUG
  attachDevConsole();
#endif
  // WebEngine 需要在 QApplication 创建前共享 GL 上下文，显著改善嵌入页流畅度
  QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
  // Chromium 侧：关平滑滚动 / 翻译条，开 GPU 光栅
  qputenv("QTWEBENGINE_CHROMIUM_FLAGS",
          "--disable-smooth-scrolling --enable-gpu-rasterization "
          "--disable-features=TranslateUI,BackForwardCache");
  // Quick Controls 用 Basic，避免 Windows 原生浅色滚动条渗入 QML
  qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
  return Application::run(argc, argv);
}
