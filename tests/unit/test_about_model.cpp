#include "ui/about_model.h"

#include <gtest/gtest.h>

TEST(AboutModelTest, ExposesVersionAndCopy) {
  alg::AboutModel model(QStringLiteral("0.1.0-dev"));
  EXPECT_EQ(model.title(), QStringLiteral("AlgoIDE"));
  EXPECT_EQ(model.version(), QStringLiteral("0.1.0-dev"));
  EXPECT_FALSE(model.tagline().isEmpty());
  EXPECT_TRUE(model.licenseLine().contains(QStringLiteral("GPL-3.0")));
  EXPECT_TRUE(model.uiLine().contains(QStringLiteral("Qt 6.8")));
  EXPECT_TRUE(model.noteLine().contains(QStringLiteral("MinGW")));
  EXPECT_FALSE(model.licenseText().isEmpty());
}

TEST(AboutModelTest, CurrentTabClamped) {
  alg::AboutModel model(QStringLiteral("0.1.0-dev"));
  EXPECT_EQ(model.currentTab(), 0);
  model.setCurrentTab(1);
  EXPECT_EQ(model.currentTab(), 1);
  model.setCurrentTab(99);
  EXPECT_EQ(model.currentTab(), 1);
  model.setCurrentTab(-3);
  EXPECT_EQ(model.currentTab(), 0);
}
