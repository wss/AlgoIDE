#include "ui/qml_theme.h"

#include "ui/theme_palette.h"

namespace alg {

QmlTheme::QmlTheme(QObject* parent) : QObject(parent) {
  reloadFromPalette();
}

void QmlTheme::reloadFromPalette() {
  dark_ = theme::isDark();
  bg0_ = theme::bg0();
  bg1_ = theme::bg1();
  bg2_ = theme::bg2();
  bg3_ = theme::bg3();
  text0_ = theme::text0();
  text1_ = theme::text1();
  text2_ = theme::text2();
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
