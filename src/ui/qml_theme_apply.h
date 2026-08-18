#pragma once

#include <QPalette>
#include <QQuickItem>
#include <QQuickWidget>

#include "ui/qml_theme.h"

namespace alg {

// QML 主题契约（换壳后债 2026-08-19）：
// - 上下文属性名固定为 theme（QmlTheme*）；共享控件入参用 uiTheme，禁止写 theme: theme。
// - 每个 QQuickWidget 在首次加载与 refreshTheme() 时调用本函数。
inline void applyQmlThemeToQuickWidget(QQuickWidget* view, QmlTheme* theme) {
  if (!view || !theme) return;
  theme->refresh();
  view->setClearColor(theme->bg1());
  QPalette pal = view->palette();
  pal.setColor(QPalette::Window, theme->bg1());
  pal.setColor(QPalette::Base, theme->bg0());
  pal.setColor(QPalette::AlternateBase, theme->bg2());
  pal.setColor(QPalette::Text, theme->text0());
  pal.setColor(QPalette::WindowText, theme->text0());
  pal.setColor(QPalette::Button, theme->bg2());
  pal.setColor(QPalette::ButtonText, theme->text0());
  pal.setColor(QPalette::PlaceholderText, theme->text2());
  pal.setColor(QPalette::Highlight, theme->lineAccent());
  pal.setColor(QPalette::HighlightedText, theme->text0());
  view->setPalette(pal);
  if (view->rootObject()) view->rootObject()->update();
}

}  // namespace alg
