#include <gtest/gtest.h>

#include <QAction>
#include <QApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMenuBar>
#include <QSignalSpy>
#include <QSplitter>
#include <QTabWidget>
#include <QTest>
#include <QTimer>

#include "plugins/plugin_manager.h"
#include "ui/code_editor_view.h"
#include "ui/main_window.h"
#include "ui/qml_theme.h"
#include "ui/theme_palette.h"

namespace {

QAction* action(const MainWindow& window, const QString& name) {
  QAction* result = window.findChild<QAction*>(name);
  EXPECT_NE(result, nullptr) << name.toStdString();
  return result;
}

QByteArray layoutJson(const QString& state) {
  return QJsonDocument::fromJson(QByteArray::fromBase64(state.toLatin1())).toJson();
}

void expectSameSplitProportions(const QList<int>& actual, const QList<int>& expected) {
  ASSERT_EQ(actual.size(), expected.size());
  ASSERT_FALSE(expected.isEmpty());
  int actualTotal = 0;
  int expectedTotal = 0;
  for (int size : actual) actualTotal += size;
  for (int size : expected) expectedTotal += size;
  ASSERT_GT(actualTotal, 0);
  ASSERT_GT(expectedTotal, 0);
  for (qsizetype i = 0; i < actual.size(); ++i) {
    EXPECT_GT(actual[i], 0);
    // QSplitter 会按恢复后的实际窗口几何重新分配像素；不同屏幕／DPI 下应保留比例，
    // 而不是要求跨窗口管理器的像素值完全相等。
    EXPECT_NEAR(static_cast<double>(actual[i]) / actualTotal,
                static_cast<double>(expected[i]) / expectedTotal, 0.02)
        << "splitter index " << i;
  }
}

class MainWindowTest : public ::testing::Test {
 protected:
  void SetUp() override {
    window_ = std::make_unique<MainWindow>();
    window_->show();
    QTest::qWait(30);
  }

  void TearDown() override { window_.reset(); }

  std::unique_ptr<MainWindow> window_;
};

TEST_F(MainWindowTest, LayoutRoundTripRestoresSizesAndPanelVisibility) {
  auto* top = window_->findChild<QSplitter*>(QStringLiteral("topSplitter"));
  auto* vertical = window_->findChild<QSplitter*>(QStringLiteral("verticalSplitter"));
  ASSERT_NE(top, nullptr);
  ASSERT_NE(vertical, nullptr);
  top->setSizes({310, 690, 340});
  vertical->setSizes({570, 260});
  const QList<int> expectedTop = top->sizes();
  const QList<int> expectedVertical = vertical->sizes();
  const QString state = window_->layoutState();

  MainWindow restored;
  ASSERT_TRUE(restored.restoreLayoutState(state));
  restored.show();
  QTest::qWait(30);
  auto* restoredTop = restored.findChild<QSplitter*>(QStringLiteral("topSplitter"));
  auto* restoredVertical = restored.findChild<QSplitter*>(QStringLiteral("verticalSplitter"));
  ASSERT_NE(restoredTop, nullptr);
  ASSERT_NE(restoredVertical, nullptr);
  expectSameSplitProportions(restoredTop->sizes(), expectedTop);
  expectSameSplitProportions(restoredVertical->sizes(), expectedVertical);
  EXPECT_TRUE(restored.isPanelVisible(MainWindow::Panel::Problems));
  EXPECT_TRUE(restored.isPanelVisible(MainWindow::Panel::Detail));
  EXPECT_TRUE(restored.isPanelVisible(MainWindow::Panel::Bottom));
}

TEST_F(MainWindowTest, LayoutRestoresHiddenPanelsBeforeTopLevelShow) {
  window_->setPanelVisible(MainWindow::Panel::Problems, false);
  window_->setPanelVisible(MainWindow::Panel::Bottom, false);
  const QString state = window_->layoutState();

  MainWindow restored;
  QSignalSpy changed(&restored, &MainWindow::layoutChanged);
  ASSERT_TRUE(restored.restoreLayoutState(state));
  EXPECT_FALSE(restored.isPanelVisible(MainWindow::Panel::Problems));
  EXPECT_TRUE(restored.isPanelVisible(MainWindow::Panel::Detail));
  EXPECT_FALSE(restored.isPanelVisible(MainWindow::Panel::Bottom));
  EXPECT_FALSE(action(restored, QStringLiteral("toggleProblemsPanelAction"))->isChecked());
  EXPECT_TRUE(action(restored, QStringLiteral("toggleDetailPanelAction"))->isChecked());
  EXPECT_FALSE(action(restored, QStringLiteral("toggleBottomPanelAction"))->isChecked());
  EXPECT_EQ(changed.count(), 0);
  // 分割尺寸和窗口几何需要顶层窗口显示后再断言（见上一项测试）。
}

TEST_F(MainWindowTest, LayoutRejectsCorruptAndUnsupportedInput) {
  const QString before = window_->layoutState();
  EXPECT_FALSE(window_->restoreLayoutState(QString()));
  EXPECT_FALSE(window_->restoreLayoutState(QStringLiteral("not-base64")));
  EXPECT_FALSE(window_->restoreLayoutState(QByteArray("not-json").toBase64()));
  QJsonObject wrongVersion{{QStringLiteral("version"), 2}};
  EXPECT_FALSE(window_->restoreLayoutState(
      QJsonDocument(wrongVersion).toJson(QJsonDocument::Compact).toBase64()));
  QJsonDocument document = QJsonDocument::fromJson(QByteArray::fromBase64(before.toLatin1()));
  QJsonObject truncated = document.object();
  truncated.insert(QStringLiteral("topSplitter"), QStringLiteral("%%%%"));
  EXPECT_FALSE(window_->restoreLayoutState(
      QJsonDocument(truncated).toJson(QJsonDocument::Compact).toBase64()));
  EXPECT_EQ(layoutJson(window_->layoutState()), layoutJson(before));
}

TEST_F(MainWindowTest, PanelActionsStayInSyncAndBottomActivationRestoresVisibility) {
  auto* problems = action(*window_, QStringLiteral("toggleProblemsPanelAction"));
  auto* detail = action(*window_, QStringLiteral("toggleDetailPanelAction"));
  auto* bottom = action(*window_, QStringLiteral("toggleBottomPanelAction"));
  ASSERT_NE(problems, nullptr);
  ASSERT_NE(detail, nullptr);
  ASSERT_NE(bottom, nullptr);
  problems->trigger();
  EXPECT_FALSE(window_->isPanelVisible(MainWindow::Panel::Problems));
  detail->trigger();
  EXPECT_FALSE(window_->isPanelVisible(MainWindow::Panel::Detail));
  bottom->trigger();
  EXPECT_FALSE(window_->isPanelVisible(MainWindow::Panel::Bottom));

  window_->activateBottomTab(MainWindow::BottomTab::Debug);
  EXPECT_TRUE(window_->isPanelVisible(MainWindow::Panel::Bottom));
  EXPECT_TRUE(bottom->isChecked());
  auto* tabs = window_->findChild<QTabWidget*>(QStringLiteral("bottomTabs"));
  ASSERT_NE(tabs, nullptr);
  EXPECT_EQ(tabs->currentIndex(), static_cast<int>(MainWindow::BottomTab::Debug));
}

TEST_F(MainWindowTest, CloseRequestsImmediateLayoutSave) {
  QSignalSpy save(window_.get(), &MainWindow::layoutSaveRequested);
  window_->close();
  EXPECT_EQ(save.count(), 1);
}

TEST_F(MainWindowTest, ProblemLoginAndBusyControlRunActions) {
  QAction* run = action(*window_, QStringLiteral("runAction"));
  QAction* test = action(*window_, QStringLiteral("testAction"));
  QAction* compile = action(*window_, QStringLiteral("compileAction"));
  QAction* submit = action(*window_, QStringLiteral("submitAction"));
  ASSERT_NE(run, nullptr);
  ASSERT_NE(test, nullptr);
  ASSERT_NE(compile, nullptr);
  ASSERT_NE(submit, nullptr);
  EXPECT_FALSE(run->isEnabled());
  EXPECT_FALSE(test->isEnabled());
  EXPECT_FALSE(compile->isEnabled());
  EXPECT_FALSE(submit->isEnabled());
  EXPECT_TRUE(window_->editor()->isReadOnly());

  window_->setProblemSelected(true);
  EXPECT_TRUE(run->isEnabled());
  EXPECT_TRUE(test->isEnabled());
  EXPECT_TRUE(compile->isEnabled());
  EXPECT_FALSE(submit->isEnabled());
  EXPECT_FALSE(window_->editor()->isReadOnly());

  window_->setSessionStatus(QStringLiteral("tester"));
  EXPECT_TRUE(submit->isEnabled());
  window_->setStatusBusy(true);
  EXPECT_FALSE(run->isEnabled());
  EXPECT_FALSE(test->isEnabled());
  EXPECT_FALSE(compile->isEnabled());
  EXPECT_FALSE(submit->isEnabled());
  window_->setStatusBusy(false);
  EXPECT_TRUE(submit->isEnabled());

  window_->setProblemSelected(false);
  EXPECT_FALSE(run->isEnabled());
  EXPECT_FALSE(submit->isEnabled());
  EXPECT_TRUE(window_->editor()->isReadOnly());
}

TEST_F(MainWindowTest, NativeStatusBarReflectsSessionBusyToolchainAndNetwork) {
  auto* ready = window_->findChild<QLabel*>(QStringLiteral("statusReady"));
  auto* session = window_->findChild<QLabel*>(QStringLiteral("statusSession"));
  auto* toolchain = window_->findChild<QLabel*>(QStringLiteral("statusToolchain"));
  auto* network = window_->findChild<QLabel*>(QStringLiteral("statusNetwork"));
  ASSERT_NE(ready, nullptr);
  ASSERT_NE(session, nullptr);
  ASSERT_NE(toolchain, nullptr);
  ASSERT_NE(network, nullptr);

  window_->setStatusBusy(true);
  EXPECT_TRUE(ready->text().contains(QStringLiteral("忙碌")));
  window_->setSessionStatus(QStringLiteral("tester"));
  EXPECT_TRUE(session->text().contains(QStringLiteral("tester")));
  window_->setToolchainName(QStringLiteral("MinGW-w64 g++ 15.1.0"));
  EXPECT_EQ(toolchain->text(), QStringLiteral("MinGW-w64 g++ 15.1.0"));
  window_->setNetworkStatus(QStringLiteral("网络：不可用"));
  EXPECT_TRUE(network->isVisible());
  window_->setNetworkStatus(QString());
  EXPECT_FALSE(network->isVisible());
  window_->setStatusBusy(false);
  EXPECT_TRUE(ready->text().contains(QStringLiteral("就绪")));

  const QString longUser = QStringLiteral("very-long-leetcode-user-name-").repeated(4);
  window_->setSessionStatus(longUser);
  EXPECT_LE(session->maximumWidth(), 220);
  EXPECT_LE(session->fontMetrics().horizontalAdvance(session->text()), 200);
  EXPECT_TRUE(session->toolTip().contains(longUser));
}

TEST_F(MainWindowTest, DebugAvailabilityAndStateControlActions) {
  QAction* debug = action(*window_, QStringLiteral("debugAction"));
  QAction* stop = action(*window_, QStringLiteral("debugStopAction"));
  QAction* over = action(*window_, QStringLiteral("stepOverAction"));
  QAction* into = action(*window_, QStringLiteral("stepIntoAction"));
  QAction* out = action(*window_, QStringLiteral("stepOutAction"));
  ASSERT_NE(debug, nullptr);
  ASSERT_NE(stop, nullptr);
  ASSERT_NE(over, nullptr);
  ASSERT_NE(into, nullptr);
  ASSERT_NE(out, nullptr);
  window_->setProblemSelected(true);
  EXPECT_FALSE(debug->isEnabled());
  EXPECT_FALSE(stop->isEnabled());

  window_->setDebugAvailable(true);
  EXPECT_TRUE(debug->isEnabled());
  for (const alg::DebugState state :
       {alg::DebugState::Starting, alg::DebugState::Running, alg::DebugState::Stopped}) {
    window_->setDebugState(state);
    EXPECT_TRUE(stop->isEnabled());
    const bool stopped = state == alg::DebugState::Stopped;
    EXPECT_EQ(over->isEnabled(), stopped);
    EXPECT_EQ(into->isEnabled(), stopped);
    EXPECT_EQ(out->isEnabled(), stopped);
    EXPECT_EQ(debug->isEnabled(), stopped);
  }
  window_->setDebugState(alg::DebugState::Idle);
  EXPECT_TRUE(debug->isEnabled());
  EXPECT_FALSE(stop->isEnabled());
  EXPECT_FALSE(over->isEnabled());
  window_->setDebugAvailable(false);
  EXPECT_FALSE(debug->isEnabled());
}

TEST_F(MainWindowTest, MenuBarKeepsAllEntryPointsVisible) {
  auto* bar = window_->menuBar();
  ASSERT_NE(bar, nullptr);
  QTRY_VERIFY_WITH_TIMEOUT(bar->isVisible(), 1000);
  QTRY_VERIFY_WITH_TIMEOUT(bar->height() > 0, 1000);
  EXPECT_GE(bar->actions().size(), 5);
  for (const QString& title :
       {QStringLiteral("编辑"), QStringLiteral("运行"), QStringLiteral("视图"),
        QStringLiteral("工具"), QStringLiteral("帮助")}) {
    bool found = false;
    for (QAction* entry : bar->actions()) {
      if (entry->text().contains(title)) {
        found = true;
        ASSERT_NE(entry->menu(), nullptr);
        EXPECT_FALSE(entry->menu()->actions().isEmpty());
      }
    }
    EXPECT_TRUE(found) << title.toStdString();
  }
}

TEST_F(MainWindowTest, UndoRedoAndThemeActionsAreWired) {
  QAction* undo = action(*window_, QStringLiteral("undoAction"));
  QAction* redo = action(*window_, QStringLiteral("redoAction"));
  ASSERT_NE(undo, nullptr);
  ASSERT_NE(redo, nullptr);
  window_->setProblemSelected(true);
  window_->editor()->setFocus();
  QTest::keyClicks(window_->editor(), QStringLiteral("int value;"));
  EXPECT_TRUE(window_->editor()->document()->isUndoAvailable());
  EXPECT_TRUE(undo->isEnabled());
  undo->trigger();
  EXPECT_TRUE(window_->editor()->document()->isRedoAvailable());
  EXPECT_TRUE(redo->isEnabled());
  redo->trigger();
  EXPECT_EQ(window_->editor()->toPlainText(), QStringLiteral("int value;"));

  QSignalSpy themeChanged(window_.get(), &MainWindow::themeChanged);
  action(*window_, QStringLiteral("lightThemeAction"))->trigger();
  EXPECT_FALSE(alg::theme::isDark());
  EXPECT_EQ(themeChanged.count(), 1);
  action(*window_, QStringLiteral("darkThemeAction"))->trigger();
  EXPECT_TRUE(alg::theme::isDark());
  EXPECT_EQ(themeChanged.count(), 2);
}

TEST(QmlThemeTest, MotionTokensRespectReducedAnimationOverride) {
  const QByteArray original = qgetenv("ALGOIDE_ANIMATIONS");
  const bool hadOriginal = qEnvironmentVariableIsSet("ALGOIDE_ANIMATIONS");

  qputenv("ALGOIDE_ANIMATIONS", QByteArrayLiteral("1"));
  alg::QmlTheme enabled;
  EXPECT_TRUE(enabled.animationsEnabled());
  EXPECT_EQ(enabled.motionFast(), 90);
  EXPECT_EQ(enabled.motionNormal(), 160);
  EXPECT_DOUBLE_EQ(enabled.pressScale(), 0.985);

  qputenv("ALGOIDE_ANIMATIONS", QByteArrayLiteral("0"));
  alg::QmlTheme disabled;
  EXPECT_FALSE(disabled.animationsEnabled());
  EXPECT_EQ(disabled.motionFast(), 0);
  EXPECT_EQ(disabled.motionNormal(), 0);
  EXPECT_DOUBLE_EQ(disabled.pressScale(), 1.0);

  // refresh() 同时重读系统偏好和诊断覆盖，不能保留过期的动画参数。
  enabled.refresh();
  EXPECT_FALSE(enabled.animationsEnabled());
  EXPECT_EQ(enabled.motionNormal(), 0);
  qputenv("ALGOIDE_ANIMATIONS", QByteArrayLiteral("invalid"));
  disabled.refresh();
  EXPECT_EQ(disabled.motionFast(), disabled.animationsEnabled() ? 90 : 0);

  if (hadOriginal)
    qputenv("ALGOIDE_ANIMATIONS", original);
  else
    qunsetenv("ALGOIDE_ANIMATIONS");
}

TEST(QmlThemeTest, SolidColorsFollowBothPalettes) {
  const alg::theme::Mode original = alg::theme::mode();
  alg::QmlTheme model;
  alg::theme::setMode(alg::theme::Mode::Dark);
  model.refresh();
  EXPECT_EQ(model.solid(), alg::theme::solid());
  EXPECT_EQ(model.solidInk(), alg::theme::solidInk());
  alg::theme::setMode(alg::theme::Mode::Light);
  model.refresh();
  EXPECT_EQ(model.solid(), alg::theme::solid());
  EXPECT_EQ(model.solidInk(), alg::theme::solidInk());
  alg::theme::setMode(original);
  model.refresh();
}

}  // namespace

TEST(MainWindowDestructionTest, TimerContextsDisconnectBeforeEditorAndWindowDestruction) {
  alg::editor::PluginManager plugins;
  plugins.addSearchPath(QString::fromUtf8(ALGOIDE_PLUGIN_DIR));
  ASSERT_GT(plugins.loadAll(), 0);

  auto window = std::make_unique<MainWindow>();
  window->editor()->setPluginManager(&plugins);
  auto* autosaveTimer = new QTimer;
  auto* layoutSaveTimer = new QTimer;
  bool autosaveRestarted = false;
  bool layoutRestarted = false;
  bool closeSaveHandled = false;
  QObject::connect(window->editor(), &alg::CodeEditorView::textEdited, autosaveTimer,
                   [autosaveTimer, &autosaveRestarted]() {
                     autosaveRestarted = true;
                     autosaveTimer->start();
                   });
  QObject::connect(window.get(), &MainWindow::layoutChanged, layoutSaveTimer,
                   [layoutSaveTimer, &layoutRestarted]() {
                     layoutRestarted = true;
                     layoutSaveTimer->start();
                   });
  QObject::connect(window.get(), &MainWindow::layoutSaveRequested, layoutSaveTimer,
                   [layoutSaveTimer, &closeSaveHandled]() {
                     closeSaveHandled = true;
                     layoutSaveTimer->stop();
                   });

  // 模拟 Application::run 的栈对象逆序析构：定时器先于窗口销毁，Qt 应自动断开。
  delete autosaveTimer;
  delete layoutSaveTimer;
  window->editor()->setPlainText(QStringLiteral("class Solution {};"));
  emit window->layoutChanged();
  window->close();
  EXPECT_FALSE(autosaveRestarted);
  EXPECT_FALSE(layoutRestarted);
  EXPECT_FALSE(closeSaveHandled);

  // 真实高亮器在编辑器析构时解绑 QTextDocument；此处不得再访问两个旧定时器。
  window.reset();
  EXPECT_FALSE(autosaveRestarted);
  EXPECT_FALSE(layoutRestarted);
  EXPECT_FALSE(closeSaveHandled);
}
