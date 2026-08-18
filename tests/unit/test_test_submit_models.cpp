#include "ui/submit_panel_bridge.h"
#include "ui/test_panel_bridge.h"

#include <QColor>
#include <QSignalSpy>

#include <gtest/gtest.h>

TEST(TestPanelBridgeTest, SelectedRowAndSummaryNotify) {
  alg::TestPanelBridge bridge;
  QSignalSpy rowSpy(&bridge, &alg::TestPanelBridge::selectedRowChanged);
  QSignalSpy summarySpy(&bridge, &alg::TestPanelBridge::summaryChanged);
  QSignalSpy detailSpy(&bridge, &alg::TestPanelBridge::detailChanged);
  QSignalSpy editSpy(&bridge, &alg::TestPanelBridge::editRequested);

  bridge.setSelectedRow(2);
  EXPECT_EQ(bridge.selectedRow(), 2);
  EXPECT_EQ(rowSpy.count(), 1);

  bridge.setSummary(QStringLiteral("通过 1 / 2"), QColor(Qt::green));
  EXPECT_EQ(bridge.summaryText(), QStringLiteral("通过 1 / 2"));
  EXPECT_EQ(summarySpy.count(), 1);

  bridge.setDetail(QStringLiteral("case_001 · 状态：通过"), QColor(Qt::green),
                   QStringLiteral("in"), QStringLiteral("exp"), QStringLiteral("act"));
  EXPECT_EQ(bridge.inputText(), QStringLiteral("in"));
  EXPECT_EQ(bridge.expectedText(), QStringLiteral("exp"));
  EXPECT_EQ(bridge.actualText(), QStringLiteral("act"));
  EXPECT_EQ(detailSpy.count(), 1);

  bridge.requestEdit();
  EXPECT_EQ(editSpy.count(), 1);
}

TEST(SubmitPanelBridgeTest, StatusErrorDetailAndHistory) {
  alg::SubmitPanelBridge bridge;
  QSignalSpy statusSpy(&bridge, &alg::SubmitPanelBridge::statusChanged);
  QSignalSpy errorSpy(&bridge, &alg::SubmitPanelBridge::errorChanged);
  QSignalSpy detailSpy(&bridge, &alg::SubmitPanelBridge::detailChanged);
  QSignalSpy histSpy(&bridge, &alg::SubmitPanelBridge::historyActivated);

  bridge.setStatus(QStringLiteral("判题完成"), QColor(Qt::white));
  EXPECT_EQ(bridge.statusText(), QStringLiteral("判题完成"));
  EXPECT_EQ(statusSpy.count(), 1);

  bridge.setError(true, QStringLiteral("网络错误"));
  EXPECT_TRUE(bridge.errorVisible());
  EXPECT_EQ(bridge.errorText(), QStringLiteral("网络错误"));
  EXPECT_EQ(errorSpy.count(), 1);

  bridge.setDetailText(QStringLiteral("详情"));
  EXPECT_EQ(bridge.detailText(), QStringLiteral("详情"));
  EXPECT_EQ(detailSpy.count(), 1);

  bridge.activateHistory(42);
  ASSERT_EQ(histSpy.count(), 1);
  EXPECT_EQ(histSpy.at(0).at(0).toInt(), 42);

  bridge.activateHistory(0);
  EXPECT_EQ(histSpy.count(), 1);
}
