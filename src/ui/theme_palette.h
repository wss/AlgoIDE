#pragma once

#include <QColor>

// 主题调色板（与 theme.qss 对齐，供自绘组件使用）。
// 瑞士风约束：颜色数量克制，强调色单一。
// 与 theme.qss 的对应关系（两处必须保持同步）：
//   bg0/bg1/bg2/bg3 ↔ #1E1E1E/#252526/#2D2D30/#37373D
//   scrollHandle/scrollHandleHover ↔ 滚动条滑块 #3A3A3D/#4A4A4D
//   pressedBg ↔ 按钮按下 #2A2A2C
//   overlayDim ↔ 遮罩 rgba(20,20,22,0.82)

namespace alg::theme {

inline const QColor bg0() {
  return QColor(0x1E, 0x1E, 0x1E);
}  // 窗口
inline const QColor bg1() {
  return QColor(0x25, 0x25, 0x26);
}  // 面板
inline const QColor bg2() {
  return QColor(0x2D, 0x2D, 0x30);
}  // 悬停/输入
inline const QColor bg3() {
  return QColor(0x37, 0x37, 0x3D);
}  // 选中/边框
inline const QColor text0() {
  return QColor(0xD4, 0xD4, 0xD4);
}  // 主文本
inline const QColor text1() {
  return QColor(0x9D, 0xA5, 0xB4);
}  // 次级文本
inline const QColor text2() {
  return QColor(0x6E, 0x76, 0x81);
}  // 弱化文本
inline const QColor accent() {
  return QColor(0x4F, 0xC3, 0xF7);
}  // 强调色
inline const QColor easy() {
  return QColor(0x3F, 0xB9, 0x50);
}  // 难度 Easy
inline const QColor medium() {
  return QColor(0xE3, 0xB3, 0x41);
}  // 难度 Medium
inline const QColor hard() {
  return QColor(0xF8, 0x51, 0x49);
}  // 难度 Hard
inline const QColor scrollHandle() {
  return QColor(0x3A, 0x3A, 0x3D);
}  // 滚动条滑块
inline const QColor scrollHandleHover() {
  return QColor(0x4A, 0x4A, 0x4D);
}  // 滚动条滑块悬停
inline const QColor pressedBg() {
  return QColor(0x2A, 0x2A, 0x2C);
}  // 按钮按下
inline const QColor overlayDim() {
  return QColor(20, 20, 22, 209);
}  // 遮罩层（0.82 alpha）

// 难度 → 颜色（未知难度返回次级文本色）
inline QColor difficultyColor(const QString& difficulty) {
  const QString d = difficulty.toLower();
  if (d == "easy") return easy();
  if (d == "medium") return medium();
  if (d == "hard") return hard();
  return text1();
}

}  // namespace alg::theme
