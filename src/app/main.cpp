#include "app/application.h"

#include <QCoreApplication>

int main(int argc, char* argv[]) {
  // WebEngine 需要在 QApplication 创建前共享 GL 上下文，显著改善嵌入页流畅度
  QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
  // Chromium 侧：关平滑滚动 / 翻译条，开 GPU 光栅
  qputenv("QTWEBENGINE_CHROMIUM_FLAGS",
          "--disable-smooth-scrolling --enable-gpu-rasterization "
          "--disable-features=TranslateUI,BackForwardCache");
  return Application::run(argc, argv);
}
