#pragma once

#include <QApplication>

#include "ui/theme_palette.h"

namespace alg::theme {

// 应用全局 QSS + QPalette（不改业务逻辑）。切换主题时调用。
void applyApplicationTheme(QApplication& app, Mode mode);

// 仅刷新已存在的 QMenu（Windows 原生菜单常忽略全局 QSS）。
void refreshMenus(QApplication& app);

}  // namespace alg::theme
