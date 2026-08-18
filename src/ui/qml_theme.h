#pragma once

#include <QColor>
#include <QObject>

// 把 theme_palette.h 暴露给 QML。切主题时 refresh() 重算缓存色并 emit changed。

namespace alg {

class QmlTheme : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool dark READ dark NOTIFY changed)
  Q_PROPERTY(int revision READ revision NOTIFY changed)
  Q_PROPERTY(QColor bg0 READ bg0 NOTIFY changed)
  Q_PROPERTY(QColor bg1 READ bg1 NOTIFY changed)
  Q_PROPERTY(QColor bg2 READ bg2 NOTIFY changed)
  Q_PROPERTY(QColor bg3 READ bg3 NOTIFY changed)
  Q_PROPERTY(QColor text0 READ text0 NOTIFY changed)
  Q_PROPERTY(QColor text1 READ text1 NOTIFY changed)
  Q_PROPERTY(QColor text2 READ text2 NOTIFY changed)
  Q_PROPERTY(QColor lineAccent READ lineAccent NOTIFY changed)
  Q_PROPERTY(QColor easy READ easy NOTIFY changed)
  Q_PROPERTY(QColor medium READ medium NOTIFY changed)
  Q_PROPERTY(QColor hard READ hard NOTIFY changed)
  Q_PROPERTY(QColor scrollTrack READ scrollTrack NOTIFY changed)
  Q_PROPERTY(QColor scrollHandle READ scrollHandle NOTIFY changed)
  Q_PROPERTY(QColor scrollHandleHover READ scrollHandleHover NOTIFY changed)

 public:
  explicit QmlTheme(QObject* parent = nullptr);

  bool dark() const { return dark_; }
  int revision() const { return revision_; }
  QColor bg0() const { return bg0_; }
  QColor bg1() const { return bg1_; }
  QColor bg2() const { return bg2_; }
  QColor bg3() const { return bg3_; }
  QColor text0() const { return text0_; }
  QColor text1() const { return text1_; }
  QColor text2() const { return text2_; }
  QColor lineAccent() const { return lineAccent_; }
  QColor easy() const { return easy_; }
  QColor medium() const { return medium_; }
  QColor hard() const { return hard_; }
  QColor scrollTrack() const { return scrollTrack_; }
  QColor scrollHandle() const { return scrollHandle_; }
  QColor scrollHandleHover() const { return scrollHandleHover_; }

 public slots:
  void refresh();

 signals:
  void changed();

 private:
  void reloadFromPalette();

  bool dark_ = true;
  int revision_ = 0;
  QColor bg0_, bg1_, bg2_, bg3_;
  QColor text0_, text1_, text2_;
  QColor lineAccent_;
  QColor easy_, medium_, hard_;
  QColor scrollTrack_, scrollHandle_, scrollHandleHover_;
};

}  // namespace alg
