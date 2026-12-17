#include "ui/qml_theme.h"

#include "ui/smooth_item.h"
#include "ui/theme_palette.h"

#include <QByteArray>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace alg {
namespace {

bool animationsEnabledByPlatform() {
  // 自动化和诊断可显式覆盖；其他值不静默改变系统设置。
  const QByteArray override = qgetenv("ALGOIDE_ANIMATIONS");
  if (override == "0") return false;
  if (override == "1") return true;

#ifdef Q_OS_WIN
  BOOL enabled = TRUE;
  if (::SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0))
    return enabled != FALSE;
#endif
  return true;
}

}  // namespace

QmlTheme::QmlTheme(QObject* parent) : QObject(parent) {
  // 所有 QQuickWidget 都在 setSource 前创建主题；统一注册共享 squircle 类型。
  registerSmoothQmlTypes();
  reloadFromPalette();
}

void QmlTheme::reloadFromPalette() {
  // Windows 的辅助功能偏好在创建和主题刷新时读取；0/1 仅用于诊断覆盖。
  dark_ = theme::isDark();
  animationsEnabled_ = animationsEnabledByPlatform();
  motionFast_ = animationsEnabled_ ? 90 : 0;
  motionNormal_ = animationsEnabled_ ? 160 : 0;
  pressScale_ = animationsEnabled_ ? 0.985 : 1.0;
  bg0_ = theme::bg0();
  bg1_ = theme::bg1();
  bg2_ = theme::bg2();
  bg3_ = theme::bg3();
  text0_ = theme::text0();
  text1_ = theme::text1();
  text2_ = theme::text2();
  solid_ = theme::solid();
  solidInk_ = theme::solidInk();
  lineAccent_ = theme::lineAccent();
  easy_ = theme::easy();
  medium_ = theme::medium();
  hard_ = theme::hard();
  scrollTrack_ = theme::scrollTrack();
  scrollHandle_ = theme::scrollHandle();
  scrollHandleHover_ = theme::scrollHandleHover();
}

void QmlTheme::refresh() {
  reloadFromPalette();
  ++revision_;
  emit changed();
}

}  // namespace alg
