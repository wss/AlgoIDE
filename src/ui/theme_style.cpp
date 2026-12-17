#include "ui/theme_style.h"

#include <QApplication>
#include <QFile>
#include <QMenu>
#include <QPalette>
#include <QStyle>
#include <QStyleFactory>
#include <QWidget>

#include "infra/log_service.h"
#include "ui/theme_palette.h"

namespace alg::theme {
namespace {

QString menuStyleSheet() {
  return QStringLiteral(
             "QMenu {"
             "  background-color: %1;"
             "  color: %2;"
             "  border: 1px solid %3;"
             "  padding: 4px;"
             "  border-radius: 0px;"
             "}"
             "QMenu::item {"
             "  background-color: transparent;"
             "  color: %2;"
             "  padding: 6px 28px 6px 28px;"
             "}"
             "QMenu::item:selected {"
             "  background-color: %4;"
             "  color: %2;"
             "}"
             "QMenu::item:checked {"
             "  color: %2;"
             "}"
             "QMenu::item:disabled {"
             "  color: %5;"
             "}"
             "QMenu::separator {"
             "  height: 1px;"
             "  background: %3;"
             "  margin: 4px 8px;"
             "}")
      .arg(bg1().name(), text0().name(), bg3().name(), bg2().name(), text2().name())
      + QStringLiteral(
            "QMenu[smoothCorners=\"true\"] { background: transparent; border: none; }"
            "QMenu[smoothCorners=\"true\"]::item:selected { background: transparent; }");
}

}  // namespace

void refreshMenus(QApplication& app) {
  const QString css = menuStyleSheet();
  for (QWidget* w : app.allWidgets()) {
    if (auto* menu = qobject_cast<QMenu*>(w)) {
      menu->setStyleSheet(css);
      QPalette pal = menu->palette();
      pal.setColor(QPalette::Window, bg1());
      pal.setColor(QPalette::WindowText, text0());
      pal.setColor(QPalette::Base, bg1());
      pal.setColor(QPalette::Text, text0());
      pal.setColor(QPalette::ButtonText, text0());
      pal.setColor(QPalette::Highlight, bg2());
      pal.setColor(QPalette::HighlightedText, text0());
      menu->setPalette(pal);
    }
  }
}

void applyApplicationTheme(QApplication& app, Mode newMode) {
  setMode(newMode);

  // Fusion 只设一次：每次 create+setStyle 会牵动全树，切主题会明显变慢。
  static bool fusionApplied = false;
  if (!fusionApplied) {
    if (QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
      app.setStyle(fusion);
      fusionApplied = true;
    }
  }

  QFile themeFile(qssResourcePath());
  if (themeFile.open(QIODevice::ReadOnly)) {
    // 直接替换 stylesheet；不必先清空再全量 polish（allWidgets 循环是切主题卡顿主因）。
    app.setStyleSheet(QString::fromUtf8(themeFile.readAll()));
  } else {
    LOG_WARN("{} 未找到，使用默认样式", qssResourcePath().toStdString());
  }

  QPalette pal;
  pal.setColor(QPalette::Window, bg1());
  pal.setColor(QPalette::WindowText, text0());
  pal.setColor(QPalette::Base, bg2());
  pal.setColor(QPalette::AlternateBase, bg1());
  pal.setColor(QPalette::Text, text0());
  pal.setColor(QPalette::Button, bg2());
  pal.setColor(QPalette::ButtonText, text0());
  pal.setColor(QPalette::Light, bg2());
  pal.setColor(QPalette::Midlight, bg1());
  pal.setColor(QPalette::Dark, bg3());
  pal.setColor(QPalette::Mid, bg3());
  pal.setColor(QPalette::Shadow, bg0());
  pal.setColor(QPalette::Highlight, lineAccent());
  pal.setColor(QPalette::HighlightedText, isDark() ? bg0() : solidInk());
  pal.setColor(QPalette::PlaceholderText, text2());
  pal.setColor(QPalette::ToolTipBase, bg1());
  pal.setColor(QPalette::ToolTipText, text0());
  pal.setColor(QPalette::Disabled, QPalette::WindowText, text2());
  pal.setColor(QPalette::Disabled, QPalette::Text, text2());
  pal.setColor(QPalette::Disabled, QPalette::ButtonText, text2());
  app.setPalette(pal);

  refreshMenus(app);
}

}  // namespace alg::theme
