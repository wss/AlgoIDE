#include "app/application.h"

#include <QCoreApplication>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#ifdef QT_DEBUG
// 开发模式（Debug 构建）：把日志接到可见控制台，便于直接运行 exe 观察运行时行为。
// 已有父控制台（如从终端启动）则挂接父控制台，否则分配新控制台窗口。
static void attachDevConsole() {
#ifdef Q_OS_WIN
  if (AttachConsole(ATTACH_PARENT_PROCESS) || AllocConsole()) {
    FILE* fp = nullptr;
    freopen_s(&fp, "CONOUT$", "w", stdout);
    freopen_s(&fp, "CONOUT$", "w", stderr);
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
  return Application::run(argc, argv);
}
