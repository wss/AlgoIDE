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

// 滚动条：暗色主题用暗轨 + 略亮滑块（避免浅色系统默认底）；浅色反之。
inline QColor scrollTrack() {
  return isDark() ? QColor(0x1A, 0x1A, 0x1A) : QColor(0xEE, 0xEE, 0xEA);
}
inline QColor scrollHandle() {
  return isDark() ? QColor(0x58, 0x58, 0x58) : QColor(0xC0, 0xC0, 0xBA);
}
inline QColor scrollHandleHover() {
  return isDark() ? QColor(0x72, 0x72, 0x72) : QColor(0xA8, 0xA8, 0xA2);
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

// ---- 编辑器语义色（高亮器 / 行号区 / 补全菜单；dark/light 双套） ----
inline QColor syntaxKeyword() {  // if/for/return 等关键字
  return isDark() ? QColor(0x7A, 0xA2, 0xF7) : QColor(0x1F, 0x6F, 0xEB);
}
inline QColor syntaxType() {  // 内置类型 + STL/LC 类名
  return isDark() ? QColor(0x5F, 0xD4, 0x8B) : QColor(0x1A, 0x7F, 0x37);
}
inline QColor syntaxFunction() {  // 函数名
  return isDark() ? QColor(0xFF, 0xB8, 0x6C) : QColor(0x82, 0x50, 0xDF);
}
inline QColor syntaxString() {
  return isDark() ? QColor(0xE3, 0xB3, 0x41) : QColor(0x9A, 0x67, 0x00);
}
inline QColor syntaxNumber() {
  return isDark() ? QColor(0x7E, 0xE0, 0xE6) : QColor(0xB3, 0x59, 0x00);
}
inline QColor syntaxComment() {  // 注释
  return isDark() ? QColor(0x6E, 0x6E, 0x6A) : QColor(0x6E, 0x6E, 0x6A);
}
inline QColor syntaxPreprocessor() {  // #include 等
  return isDark() ? QColor(0xC9, 0xA2, 0xFF) : QColor(0x6C, 0x3E, 0xD9);
}
inline QColor syntaxConstant() {  // true/false/nullptr
  return isDark() ? QColor(0xFF, 0x7B, 0x72) : QColor(0xC0, 0x5E, 0x0E);
}
inline QColor syntaxBracketMatch() {  // 配对括号高亮背景
  return isDark() ? QColor(0x3A, 0x3A, 0x3A) : QColor(0xD0, 0xD0, 0xCC);
}
inline QColor syntaxBracketError() {  // 未配对括号
  return isDark() ? QColor(0xF8, 0x51, 0x49) : QColor(0xC0, 0x2B, 0x1E);
}
inline QColor codeGutterBg() {  // 行号区背景
  return isDark() ? QColor(0x0D, 0x0D, 0x0D) : QColor(0xEC, 0xEC, 0xEA);
}
inline QColor codeGutterFg() {  // 行号文字
  return isDark() ? QColor(0x55, 0x55, 0x52) : QColor(0x9A, 0x9A, 0x94);
}
inline QColor codeCurrentLineBg() {  // 当前行背景
  return isDark() ? QColor(0x16, 0x16, 0x16) : QColor(0xEC, 0xEC, 0xEA);
}
inline QColor codeErrorLineBg() {  // 编译错误定位行背景（2.5s 临时高亮）
  return isDark() ? QColor(0x33, 0x1C, 0x1C) : QColor(0xF2, 0xD4, 0xD0);
}
inline QColor codeDebugLineBg() {
  return isDark() ? QColor(0x1C, 0x2A, 0x33) : QColor(0xD0, 0xE4, 0xF2);
}
inline QColor codeBreakpoint() {
  return isDark() ? QColor(0xF8, 0x51, 0x49) : QColor(0xC0, 0x2B, 0x1E);
}
inline QColor completionBorder() {
  return isDark() ? QColor(0x3A, 0x3A, 0x3A) : QColor(0xC0, 0xC0, 0xBC);
}
inline QColor completionSelectedBg() {
  return isDark() ? QColor(0x26, 0x26, 0x26) : QColor(0xD8, 0xD8, 0xD4);
}

inline QString qssResourcePath() {
  return isDark() ? QStringLiteral(":/resources/theme.qss")
                  : QStringLiteral(":/resources/theme_light.qss");
}

}  // namespace alg::theme
