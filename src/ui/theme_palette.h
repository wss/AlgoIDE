#pragma once

#include <QColor>
#include <QString>

// 主题调色板（与 theme.qss / theme_light.qss 对齐，供自绘组件使用）。
// 瑞士风：硬边、发丝分割、主 CTA 为 solid/solidInk，冰蓝仅作 lineAccent。
// 改动 token 时必须同步两套 QSS。

namespace alg::theme {

enum class Mode { Dark, Light };

inline Mode& modeRef() {
  static Mode m = Mode::Dark;
  return m;
}

inline Mode mode() {
  return modeRef();
}

inline void setMode(Mode m) {
  modeRef() = m;
}

inline bool isDark() {
  return mode() == Mode::Dark;
}

// ---- 表面 ----
inline QColor bg0() {
  return isDark() ? QColor(0x0F, 0x0F, 0x0F) : QColor(0xF4, 0xF4, 0xF2);
}
inline QColor bg1() {
  return isDark() ? QColor(0x14, 0x14, 0x14) : QColor(0xFA, 0xFA, 0xF8);
}
inline QColor bg2() {
  return isDark() ? QColor(0x1A, 0x1A, 0x1A) : QColor(0xFF, 0xFF, 0xFF);
}
inline QColor bg3() {
  return isDark() ? QColor(0x26, 0x26, 0x26) : QColor(0xD8, 0xD8, 0xD4);
}

// ---- 文本 ----
inline QColor text0() {
  return isDark() ? QColor(0xF2, 0xF2, 0xEE) : QColor(0x1A, 0x1A, 0x1A);
}
inline QColor text1() {
  return isDark() ? QColor(0xA8, 0xA8, 0xA4) : QColor(0x5A, 0x5A, 0x54);
}
inline QColor text2() {
  return isDark() ? QColor(0x6E, 0x6E, 0x6A) : QColor(0x8A, 0x8A, 0x84);
}

// ---- 主 CTA（白/墨对调）----
inline QColor solid() {
  return isDark() ? QColor(0xF2, 0xF2, 0xF0) : QColor(0x1A, 0x1A, 0x1A);
}
inline QColor solidInk() {
  return isDark() ? QColor(0x0A, 0x0A, 0x0A) : QColor(0xFA, 0xFA, 0xF8);
}

// ---- 线型强调（选中条等；非实心主色）----
inline QColor lineAccent() {
  return isDark() ? QColor(0x4F, 0xC3, 0xF7) : QColor(0x1A, 0x8F, 0xD6);
}
// 兼容旧名：accent ≡ lineAccent
inline QColor accent() {
  return lineAccent();
}

// ---- 语义色 ----
inline QColor easy() {
  return QColor(0x3F, 0xB9, 0x50);
}
inline QColor medium() {
  return QColor(0xE3, 0xB3, 0x41);
}
inline QColor hard() {
  return QColor(0xF8, 0x51, 0x49);
}

inline QColor scrollHandle() {
  return isDark() ? QColor(0x3A, 0x3A, 0x3A) : QColor(0xC8, 0xC8, 0xC2);
}
inline QColor scrollHandleHover() {
  return isDark() ? QColor(0x4A, 0x4A, 0x4A) : QColor(0xB0, 0xB0, 0xAA);
}
inline QColor pressedBg() {
  return isDark() ? QColor(0x12, 0x12, 0x12) : QColor(0xE8, 0xE8, 0xE4);
}
inline QColor overlayDim() {
  return isDark() ? QColor(12, 12, 12, 209) : QColor(244, 244, 242, 209);
}

inline QColor difficultyColor(const QString& difficulty) {
  const QString d = difficulty.toLower();
  if (d == "easy") return easy();
  if (d == "medium") return medium();
  if (d == "hard") return hard();
  return text1();
}

inline QString qssResourcePath() {
  return isDark() ? QStringLiteral(":/resources/theme.qss")
                  : QStringLiteral(":/resources/theme_light.qss");
}

}  // namespace alg::theme
