#include <QColor>
#include <QVariant>

#include <gtest/gtest.h>

#include "ui/error_list_model.h"
#include "ui/log_line_model.h"
#include "ui/log_panel_bridge.h"
#include "ui/output_panel_bridge.h"
#include "ui/output_text_model.h"
#include "ui/theme_palette.h"

TEST(OutputTextModelTest, SetAndAppend) {
  alg::OutputTextModel m(QStringLiteral("placeholder"));
  EXPECT_EQ(m.placeholder(), QStringLiteral("placeholder"));
  EXPECT_TRUE(m.text().isEmpty());

  m.setText(QStringLiteral("hello"));
  EXPECT_EQ(m.text(), QStringLiteral("hello"));
  m.appendText(QStringLiteral(" world"));
  EXPECT_EQ(m.text(), QStringLiteral("hello world"));
  m.appendText(QString());
  EXPECT_EQ(m.text(), QStringLiteral("hello world"));
}

TEST(OutputPanelBridgeTest, TabAndErrorClick) {
  alg::OutputPanelBridge b;
  EXPECT_EQ(b.currentTab(), 0);
  b.setCurrentTab(1);
  EXPECT_EQ(b.currentTab(), 1);
  b.setCurrentTab(99);
  EXPECT_EQ(b.currentTab(), 0);

  int row = -1;
  QObject::connect(&b, &alg::OutputPanelBridge::errorActivated, [&](int r) { row = r; });
  b.clickError(3);
  EXPECT_EQ(row, 3);
  b.clickError(-1);
  EXPECT_EQ(row, 3);
}

TEST(LogLineModelTest, RolesAndLevelColors) {
  alg::LogLineModel m;
  m.appendLines({QStringLiteral("[info] hello"), QStringLiteral("[warning] careful"),
                 QStringLiteral("[error] boom"), QStringLiteral("[critical] fatal"),
                 QStringLiteral("[debug] detail"), QStringLiteral("[trace] verbose"),
                 QStringLiteral("plain")});
  ASSERT_EQ(m.rowCount(), 7);

  const QModelIndex info = m.index(0, 0);
  EXPECT_EQ(m.data(info, alg::LogLineModel::TextRole).toString(),
            QStringLiteral("[info] hello"));
  EXPECT_EQ(m.data(info, alg::LogLineModel::ColorRole).value<QColor>(),
            alg::theme::easy());
  EXPECT_EQ(m.data(m.index(1, 0), alg::LogLineModel::ColorRole).value<QColor>(),
            alg::theme::medium());
  EXPECT_EQ(m.data(m.index(2, 0), alg::LogLineModel::ColorRole).value<QColor>(),
            alg::theme::hard());
  EXPECT_EQ(m.data(m.index(3, 0), alg::LogLineModel::ColorRole).value<QColor>(),
            alg::theme::hard());
  EXPECT_EQ(m.data(m.index(4, 0), alg::LogLineModel::ColorRole).value<QColor>(),
            alg::theme::text2());
  EXPECT_EQ(m.data(m.index(5, 0), alg::LogLineModel::ColorRole).value<QColor>(),
            alg::theme::text2());
  EXPECT_EQ(m.data(m.index(6, 0), alg::LogLineModel::ColorRole).value<QColor>(),
            alg::theme::text0());

  const auto originalMode = alg::theme::mode();
  alg::theme::setMode(alg::theme::Mode::Light);
  EXPECT_EQ(m.data(info, alg::LogLineModel::ColorRole).value<QColor>(),
            alg::theme::easy());
  EXPECT_EQ(m.data(m.index(4, 0), alg::LogLineModel::ColorRole).value<QColor>(),
            alg::theme::text2());
  alg::theme::setMode(originalMode);

  EXPECT_EQ(m.roleNames().value(alg::LogLineModel::TextRole), QByteArray("lineText"));
  EXPECT_EQ(m.roleNames().value(alg::LogLineModel::ColorRole), QByteArray("lineColor"));
}

TEST(LogLineModelTest, CapsAtMaxLines) {
  alg::LogLineModel m(3);
  m.appendLines({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"),
                 QStringLiteral("d")});
  ASSERT_EQ(m.rowCount(), 3);
  EXPECT_EQ(m.data(m.index(0, 0), Qt::DisplayRole).toString(), QStringLiteral("b"));
  EXPECT_EQ(m.data(m.index(2, 0), Qt::DisplayRole).toString(), QStringLiteral("d"));
  m.clear();
  EXPECT_EQ(m.rowCount(), 0);
}

TEST(LogPanelBridgeTest, FollowAndClear) {
  alg::LogPanelBridge b;
  EXPECT_TRUE(b.follow());
  b.setFollow(false);
  EXPECT_FALSE(b.follow());

  bool cleared = false;
  QObject::connect(&b, &alg::LogPanelBridge::clearRequested, [&]() { cleared = true; });
  b.clearDisplay();
  EXPECT_TRUE(cleared);
}

TEST(ErrorListModelTest, RoleNamesForQml) {
  alg::ErrorListModel m;
  EXPECT_EQ(m.roleNames().value(alg::ErrorListModel::FileRole), QByteArray("file"));
  EXPECT_EQ(m.roleNames().value(alg::ErrorListModel::LineRole), QByteArray("line"));
  EXPECT_EQ(m.roleNames().value(alg::ErrorListModel::MessageRole), QByteArray("message"));
}
