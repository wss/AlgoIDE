#include <QAction>
#include <QClipboard>
#include <QComboBox>
#include <QDir>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QListView>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlError>
#include <QQuickItem>
#include <QQuickWidget>
#include <QScrollBar>
#include <QSignalSpy>
#include <QStackedWidget>
#include <QStyle>
#include <QTabBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTextCursor>
#include <QWidgetAction>

#include <gtest/gtest.h>
#include <QtTest/QTest>

#include "core/compiler_service.h"
#include "core/test_engine.h"
#include "ui/completion_popup.h"
#include "ui/error_banner.h"
#include "ui/main_window.h"
#include "ui/output_panel.h"
#include "ui/problem_detail_model.h"
#include "ui/problem_detail_panel.h"
#include "ui/problems_panel.h"
#include "ui/qml_theme.h"
#include "ui/smooth_corners.h"
#include "ui/smooth_item.h"
#include "ui/smooth_widgets.h"
#include "ui/submit_panel.h"
#include "ui/test_panel.h"
#include "ui/theme_palette.h"
#include "ui/theme_style.h"

namespace {

void saveRequestedScreenshot(QWidget& widget, const QString& name) {
  const QString outputDir = qEnvironmentVariable("ALGOIDE_TEST_SCREENSHOT_DIR");
  if (outputDir.isEmpty()) return;
  ASSERT_TRUE(QDir().mkpath(outputDir));
  QCoreApplication::processEvents();
  const QImage image = widget.grab().toImage();
  ASSERT_FALSE(image.isNull());
  ASSERT_TRUE(image.save(QDir(outputDir).filePath(name + QStringLiteral(".png"))));
}

class ScopedAnimationOverride {
 public:
  explicit ScopedAnimationOverride(const QByteArray& value)
      : hadOriginal_(qEnvironmentVariableIsSet("ALGOIDE_ANIMATIONS")),
        original_(qgetenv("ALGOIDE_ANIMATIONS")) {
    qputenv("ALGOIDE_ANIMATIONS", value);
  }
  ~ScopedAnimationOverride() {
    if (hadOriginal_)
      qputenv("ALGOIDE_ANIMATIONS", original_);
    else
      qunsetenv("ALGOIDE_ANIMATIONS");
  }

 private:
  bool hadOriginal_;
  QByteArray original_;
};

TEST(SmoothCornersTest, BuildsBoundedClosedCubicPaths) {
  const QRectF rect(0, 0, 240, 120);
  for (const qreal smoothing : {0.0, 0.6, 1.0}) {
    const QPainterPath path = alg::ui::smoothRectanglePath(rect, 20, smoothing);
    ASSERT_FALSE(path.isEmpty());
    EXPECT_GT(path.elementCount(), 12);
    EXPECT_TRUE(path.contains(rect.center()));
    EXPECT_LE(path.boundingRect().left(), rect.left() + 0.01);
    EXPECT_GE(path.boundingRect().right(), rect.right() - 0.01);
    const QPointF start = path.elementAt(0);
    const QPointF end = path.elementAt(path.elementCount() - 1);
    EXPECT_NEAR(start.x(), end.x(), 0.001);
    EXPECT_NEAR(start.y(), end.y(), 0.001);
    int cubicCount = 0;
    for (int i = 0; i < path.elementCount(); ++i) {
      if (path.elementAt(i).type == QPainterPath::CurveToElement) ++cubicCount;
    }
    // QPainterPath 会合并退化/共线曲线段；验证实际曲线存在，而非绑定内部存储数量。
    EXPECT_GE(cubicCount, 4);
    EXPECT_LE(cubicCount, 12);
  }

  const QPainterPath path = alg::ui::smoothRectanglePath(rect, 20);
  const QPointF start = path.elementAt(0);
  // 顶部直边与第一段曲线的控制点共线：曲率从零渐入，不突然跳变。
  EXPECT_DOUBLE_EQ(path.elementAt(1).y, start.y());
  EXPECT_DOUBLE_EQ(path.elementAt(2).y, start.y());
  EXPECT_GT(path.elementAt(1).x, start.x());
  EXPECT_GT(path.elementAt(2).x, path.elementAt(1).x);

  QPainterPath ordinary;
  ordinary.addRoundedRect(rect, 20, 20);
  EXPECT_TRUE(path.toFillPolygon() != ordinary.toFillPolygon());
}

TEST(SmoothCornersTest, ClampsRadiusAndHandlesEmptyRectangles) {
  const QRectF tiny(0, 0, 12, 8);
  const QPainterPath path = alg::ui::smoothRectanglePath(tiny, 100, 1.0);
  ASSERT_FALSE(path.isEmpty());
  EXPECT_TRUE(path.contains(tiny.center()));
  EXPECT_TRUE(path.boundingRect().intersects(tiny));
  EXPECT_TRUE(alg::ui::smoothRectanglePath(QRectF(), 8).isEmpty());
  EXPECT_TRUE(alg::ui::smoothRectanglePath(QRectF(0, 0, 10, 0), 8).isEmpty());

  const QPainterPath square = alg::ui::smoothRectanglePath(QRectF(0, 0, 20, 20), 0);
  EXPECT_TRUE(square.toFillPolygon() == QPolygonF(QRectF(0, 0, 20, 20)));
}

TEST(SmoothQmlTest, CreatesSquircleAndPreservesButtonInteraction) {
  ScopedAnimationOverride animations(QByteArrayLiteral("1"));
  alg::theme::setMode(alg::theme::Mode::Dark);
  alg::QmlTheme theme;
  QQuickWidget view;
  view.setResizeMode(QQuickWidget::SizeRootObjectToView);
  view.engine()->rootContext()->setContextProperty(QStringLiteral("theme"), &theme);
  QStringList warnings;
  QObject::connect(view.engine(), &QQmlEngine::warnings, &view,
                   [&warnings](const QList<QQmlError>& errors) {
                     for (const QQmlError& error : errors) warnings << error.toString();
                   });
  view.resize(220, 90);
  view.setSource(QUrl(QStringLiteral("qrc:/qt/qml/AlgoIDE/qml/AlgoButton.qml")));
  ASSERT_EQ(view.status(), QQuickWidget::Ready) << view.errors().first().toString().toStdString();
  QQuickItem* root = view.rootObject();
  ASSERT_NE(root, nullptr);
  root->setProperty("text", QStringLiteral("Run"));
  root->setProperty("uiTheme", QVariant::fromValue<QObject*>(&theme));
  QCoreApplication::processEvents();
  ASSERT_TRUE(root->property("ctxOk").toBool());

  const auto surfaces = root->findChildren<alg::SmoothRectItem*>();
  ASSERT_EQ(surfaces.size(), 2);
  auto* focus = root->findChild<alg::SmoothRectItem*>(QStringLiteral("focusRing"));
  auto* background = root->findChild<alg::SmoothRectItem*>(QStringLiteral("buttonSurface"));
  ASSERT_NE(focus, nullptr);
  ASSERT_NE(background, nullptr);
  EXPECT_EQ(QQmlEngine::objectOwnership(background->border()), QQmlEngine::CppOwnership);
  EXPECT_DOUBLE_EQ(focus->radius(), 7);
  EXPECT_DOUBLE_EQ(background->radius(), 5);
  background->border()->setWidth(2);
  background->border()->setColor(QColor(QStringLiteral("#4FC3F7")));
  EXPECT_DOUBLE_EQ(background->border()->width(), 2);
  EXPECT_EQ(background->border()->color(), QColor(QStringLiteral("#4FC3F7")));

  view.show();
  ASSERT_TRUE(QTest::qWaitForWindowExposed(&view));
  root->forceActiveFocus();
  QTRY_VERIFY_WITH_TIMEOUT(root->property("activeFocus").toBool(), 1000);
  QSignalSpy clicked(root, SIGNAL(clicked()));
  QTest::mouseClick(&view, Qt::LeftButton, Qt::NoModifier, view.rect().center());
  EXPECT_EQ(clicked.count(), 1);
  ASSERT_TRUE(root->property("activeFocus").toBool());
  QTest::keyClick(view.windowHandle(), Qt::Key_Space);
  QTRY_COMPARE_WITH_TIMEOUT(clicked.count(), 2, 1000);

  const QSizeF stableGeometry(root->width(), root->height());
  QTest::mousePress(&view, Qt::LeftButton, Qt::NoModifier, view.rect().center());
  QTRY_VERIFY_WITH_TIMEOUT(background->scale() < 1.0, 1000);
  EXPECT_DOUBLE_EQ(root->width(), stableGeometry.width());
  EXPECT_DOUBLE_EQ(root->height(), stableGeometry.height());
  QTest::mouseRelease(&view, Qt::LeftButton, Qt::NoModifier, view.rect().center());
  EXPECT_EQ(clicked.count(), 3);
  QTRY_COMPARE_WITH_TIMEOUT(background->scale(), 1.0, 1000);

  QTest::keyPress(view.windowHandle(), Qt::Key_Space);
  QTRY_VERIFY_WITH_TIMEOUT(root->property("pressed").toBool(), 1000);
  QTRY_VERIFY_WITH_TIMEOUT(background->scale() < 1.0, 1000);
  QTest::keyRelease(view.windowHandle(), Qt::Key_Space);
  EXPECT_EQ(clicked.count(), 4);
  EXPECT_FALSE(root->property("pressed").toBool());
  QTRY_COMPARE_WITH_TIMEOUT(background->scale(), 1.0, 1000);

  const QColor firstColor = background->color();
  alg::theme::setMode(alg::theme::Mode::Light);
  theme.refresh();
  view.resize(246, 96);
  QTRY_COMPARE_WITH_TIMEOUT(background->width(), 246.0, 1000);
  QTRY_VERIFY_WITH_TIMEOUT(background->color() != firstColor, 1000);
  QTRY_COMPARE_WITH_TIMEOUT(background->color(), alg::theme::bg1(), 1000);
  EXPECT_FALSE(view.grabFramebuffer().isNull());
  EXPECT_TRUE(warnings.isEmpty()) << warnings.join('\n').toStdString();
  view.close();
}

TEST(SmoothQmlTest, LoadsSharedControlsWithoutMissingTypes) {
  alg::QmlTheme theme;
  for (const QString& name : {QStringLiteral("AlgoTextField"), QStringLiteral("AlgoComboBox"),
                              QStringLiteral("AlgoSpinBox"), QStringLiteral("AlgoCheckBox")}) {
    QQuickWidget view;
    view.engine()->rootContext()->setContextProperty(QStringLiteral("theme"), &theme);
    view.setSource(QUrl(QStringLiteral("qrc:/qt/qml/AlgoIDE/qml/%1.qml").arg(name)));
    ASSERT_EQ(view.status(), QQuickWidget::Ready)
        << name.toStdString() << ": " << view.errors().first().toString().toStdString();
    ASSERT_NE(view.rootObject(), nullptr);
    EXPECT_FALSE(view.rootObject()->findChildren<alg::SmoothRectItem*>().isEmpty());
    view.close();
  }
}

TEST(SmoothQmlTest, ComboBoxPopupSupportsRapidMouseAndKeyboardUse) {
  ScopedAnimationOverride animations(QByteArrayLiteral("1"));
  alg::QmlTheme theme;
  QQuickWidget view;
  view.setResizeMode(QQuickWidget::SizeRootObjectToView);
  view.engine()->rootContext()->setContextProperty(QStringLiteral("theme"), &theme);
  view.setSource(QUrl(QStringLiteral("qrc:/qt/qml/AlgoIDE/qml/AlgoComboBox.qml")));
  ASSERT_EQ(view.status(), QQuickWidget::Ready) << view.errors().first().toString().toStdString();
  QQuickItem* root = view.rootObject();
  ASSERT_NE(root, nullptr);
  root->setProperty("uiTheme", QVariant::fromValue<QObject*>(&theme));
  root->setProperty("model", QStringList({QStringLiteral("简单"), QStringLiteral("中等"),
                                          QStringLiteral("困难")}));
  view.resize(180, 40);
  view.show();
  ASSERT_TRUE(QTest::qWaitForWindowExposed(&view));
  auto* box = root->findChild<QQuickItem*>(QStringLiteral("comboBox"));
  ASSERT_NE(box, nullptr);
  auto* popup = box->property("popup").value<QObject*>();
  ASSERT_NE(popup, nullptr);
  auto* indicator = box->property("indicator").value<QQuickItem*>();
  ASSERT_NE(indicator, nullptr);

  QTest::mouseClick(&view, Qt::LeftButton, Qt::NoModifier, view.rect().center());
  QTRY_VERIFY_WITH_TIMEOUT(popup->property("visible").toBool(), 1000);
  QTRY_COMPARE_WITH_TIMEOUT(indicator->rotation(), 180.0, 1000);
  QTest::keyClick(view.windowHandle(), Qt::Key_Down);
  QTest::keyClick(view.windowHandle(), Qt::Key_Escape);
  QTRY_VERIFY_WITH_TIMEOUT(!popup->property("visible").toBool(), 1000);
  QTRY_COMPARE_WITH_TIMEOUT(indicator->rotation(), 0.0, 1000);

  box->forceActiveFocus();
  QTRY_VERIFY_WITH_TIMEOUT(box->hasActiveFocus(), 1000);
  QTest::keyClick(view.windowHandle(), Qt::Key_Down);
  QTRY_VERIFY_WITH_TIMEOUT(popup->property("visible").toBool(), 1000);
  QTest::keyClick(view.windowHandle(), Qt::Key_Escape);
  QTRY_VERIFY_WITH_TIMEOUT(!popup->property("visible").toBool(), 1000);

  for (int i = 0; i < 20; ++i) {
    ASSERT_TRUE(QMetaObject::invokeMethod(popup, "open", Qt::DirectConnection));
    ASSERT_TRUE(QMetaObject::invokeMethod(popup, "close", Qt::DirectConnection));
    QCoreApplication::processEvents();
  }
  ASSERT_TRUE(QMetaObject::invokeMethod(popup, "open", Qt::DirectConnection));
  QTRY_VERIFY_WITH_TIMEOUT(popup->property("visible").toBool(), 1000);
  ASSERT_TRUE(QMetaObject::invokeMethod(popup, "close", Qt::DirectConnection));
  QTRY_VERIFY_WITH_TIMEOUT(!popup->property("visible").toBool(), 1000);
  QTRY_COMPARE_WITH_TIMEOUT(indicator->rotation(), 0.0, 1000);
  EXPECT_EQ(root->property("currentIndex").toInt(), 0);
  view.close();
}

TEST(SmoothQmlTest, DetailAndTestPanelsSurviveDynamicContentAndResize) {
  QWidget host;
  auto* layout = new QHBoxLayout(&host);
  auto* detailPanel = new alg::ProblemDetailPanel(&host);
  auto* testPanel = new alg::TestPanel(&host);
  layout->addWidget(detailPanel, 1);
  layout->addWidget(testPanel, 1);
  host.resize(1000, 620);
  host.show();
  ASSERT_TRUE(QTest::qWaitForWindowExposed(&host));

  alg::ProblemDetail detail;
  detail.questionId = QStringLiteral("1");
  detail.frontendId = QStringLiteral("1");
  detail.title = QStringLiteral("Two Sum");
  detail.translatedTitle = QStringLiteral("两数之和");
  detail.titleSlug = QStringLiteral("two-sum");
  detail.difficulty = QStringLiteral("easy");
  detail.translatedContent = QStringLiteral("<p>给定一个整数数组，找出两个数的下标。</p>");
  detail.tags = {
      {QStringLiteral("array"), QStringLiteral("Array"), QStringLiteral("数组")},
      {QStringLiteral("hash-table"), QStringLiteral("Hash Table"), QStringLiteral("哈希表")}};
  detail.examples = {{QStringLiteral("nums = [2,7,11,15]\ntarget = 9"), QStringLiteral("[0,1]")},
                     {QStringLiteral("nums = [3,2,4]\ntarget = 6"), QStringLiteral("[1,2]")}};
  detail.codeSnippets = {
      {QStringLiteral("C++"), QStringLiteral("cpp"),
       QStringLiteral("class Solution {\npublic:\n    vector<int> twoSum();\n};")}};

  alg::TestCase testCase;
  testCase.file = QStringLiteral("case_001.in");
  testCase.input = detail.examples.first().input;
  testCase.expectedOutput = detail.examples.first().output;
  testCase.enabled = true;
  testCase.source = QStringLiteral("example");
  testPanel->setCases({testCase});
  auto* testQuick = testPanel->findChild<QQuickWidget*>();
  ASSERT_NE(testQuick, nullptr);
  ASSERT_NE(testQuick->rootObject(), nullptr);
  QTRY_COMPARE_WITH_TIMEOUT(
      testQuick->rootObject()->findChildren<QQuickItem*>(QStringLiteral("testStatusDot")).size(), 1,
      1000);
  auto* dot = testQuick->rootObject()->findChild<QQuickItem*>(QStringLiteral("testStatusDot"));
  ASSERT_NE(dot, nullptr);
  for (int i = 0; i < 24; ++i) {
    detailPanel->showDetail(detail);
    testPanel->setCases({testCase});
    testPanel->setCaseCount(1);
    alg::TestResult result;
    result.caseIndex = 0;
    result.caseId = testCase.file;
    result.passed = i % 3 == 0;
    result.timedOut = i % 3 == 2;
    result.expected = QStringLiteral("[0,1]");
    result.actual = result.passed ? result.expected : QStringLiteral("wrong");
    testPanel->setResults({result});
    const QColor expected =
        i % 3 == 0 ? alg::theme::easy() : (i % 3 == 1 ? alg::theme::hard() : alg::theme::medium());
    QTRY_COMPARE_WITH_TIMEOUT(dot->property("color").value<QColor>(), expected, 1000);
    host.resize(1000 + (i % 3) * 24, 620 + (i % 2) * 30);
    QCoreApplication::processEvents();
    EXPECT_FALSE(host.grab().isNull());
    detailPanel->showEmpty();
    QCoreApplication::processEvents();
  }
}

TEST(NativeWidgetsTest, MainWindowSurvivesFullProblemSelectionSequence) {
  alg::theme::applyApplicationTheme(*qApp, alg::theme::Mode::Dark);
  MainWindow window;
  window.show();
  ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
  EXPECT_TRUE(window.findChildren<QQuickWidget*>().isEmpty());
  EXPECT_EQ(window.problemsPanel()->minimumWidth(), 240);

  alg::Problem problem;
  problem.frontendId = QStringLiteral("1");
  problem.title = QStringLiteral("Two Sum");
  problem.titleCn = QStringLiteral("两数之和");
  problem.titleSlug = QStringLiteral("two-sum");
  problem.difficulty = QStringLiteral("easy");
  problem.tags = {{QStringLiteral("array"), QStringLiteral("Array"), QStringLiteral("数组")}};
  alg::Problem second = problem;
  second.frontendId = QStringLiteral("2");
  second.title = QStringLiteral("Add Two Numbers");
  second.titleCn = QStringLiteral("两数相加");
  second.titleSlug = QStringLiteral("add-two-numbers");
  window.problemsPanel()->setProblems({problem, second});
  QCoreApplication::processEvents();

  auto* list = window.problemsPanel()->findChild<QListView*>(QStringLiteral("problemList"));
  ASSERT_NE(list, nullptr);
  ASSERT_TRUE(list->currentIndex().isValid());
  EXPECT_EQ(list->currentIndex().row(), 0);
  QSignalSpy selected(window.problemsPanel(), &alg::ProblemsPanel::problemSelected);
  QTest::keyClick(list, Qt::Key_Return);
  ASSERT_EQ(selected.count(), 1);
  EXPECT_EQ(selected.at(0).at(0).toString(), problem.titleSlug);

  list->setFocus(Qt::OtherFocusReason);
  QTest::keyClick(list, Qt::Key_Down);
  QTRY_COMPARE_WITH_TIMEOUT(list->currentIndex().row(), 1, 1000);
  QTest::keyClick(list, Qt::Key_Return);
  ASSERT_EQ(selected.count(), 2);
  EXPECT_EQ(selected.takeLast().at(0).toString(), second.titleSlug);
  QTest::keyClick(list, Qt::Key_Up);
  QTRY_COMPARE_WITH_TIMEOUT(list->currentIndex().row(), 0, 1000);

  alg::ProblemDetail detail;
  detail.questionId = QStringLiteral("1");
  detail.frontendId = problem.frontendId;
  detail.title = problem.title;
  detail.translatedTitle = problem.titleCn;
  detail.titleSlug = problem.titleSlug;
  detail.difficulty = problem.difficulty;
  detail.tags = problem.tags;
  detail.translatedContent = QStringLiteral("<p>两数之和</p>");
  detail.examples = {{QStringLiteral("nums = [2,7,11,15]\ntarget = 9"), QStringLiteral("[0,1]")}};
  detail.codeSnippets = {
      {QStringLiteral("C++"), QStringLiteral("cpp"), QStringLiteral("class Solution {};\n")}};
  window.detailPanel()->showDetail(detail);
  window.setManualModeBanner(false);
  alg::TestCase testCase;
  testCase.file = QStringLiteral("case_001.in");
  testCase.input = detail.examples.first().input;
  testCase.expectedOutput = detail.examples.first().output;
  testCase.enabled = true;
  window.testPanel()->setCases({testCase});
  window.testPanel()->setCaseCount(1);
  window.submitPanel()->setHistory({});
  window.setProblemSelected(true);
  window.setSessionStatus(QStringLiteral("very-long-leetcode-user-name-").repeated(4));
  saveRequestedScreenshot(window, QStringLiteral("native-main-window"));

  auto* browser =
      window.detailPanel()->findChild<QTextBrowser*>(QStringLiteral("problemDetailBrowser"));
  ASSERT_NE(browser, nullptr);
  saveRequestedScreenshot(window, QStringLiteral("native-detail"));
  browser->verticalScrollBar()->setValue(browser->verticalScrollBar()->maximum());
  saveRequestedScreenshot(window, QStringLiteral("native-examples"));

  window.problemsPanel()->setKeyword(QStringLiteral("no-such-problem"));
  auto* contentStack =
      window.problemsPanel()->findChild<QStackedWidget*>(QStringLiteral("problemContentStack"));
  auto* emptyHint =
      window.problemsPanel()->findChild<QLabel*>(QStringLiteral("problemListEmptyHint"));
  ASSERT_NE(contentStack, nullptr);
  ASSERT_NE(emptyHint, nullptr);
  EXPECT_EQ(window.problemsPanel()->visibleCount(), 0);
  EXPECT_TRUE(emptyHint->isVisible());
  saveRequestedScreenshot(window, QStringLiteral("native-empty-filter"));
  auto* clearButton =
      window.problemsPanel()->findChild<QPushButton*>(QStringLiteral("emptyProblemFiltersButton"));
  ASSERT_NE(clearButton, nullptr);
  QTest::mouseClick(clearButton, Qt::LeftButton);
  EXPECT_EQ(window.problemsPanel()->visibleCount(), 2);
  EXPECT_EQ(contentStack->currentIndex(), 0);

  for (int i = 0; i < 12; ++i) {
    window.resize(1360 + (i % 2) * 24, 860 + (i % 3) * 12);
    QCoreApplication::processEvents();
    EXPECT_FALSE(window.grab().isNull());
  }
}

TEST(OutputPanelInteractionTest, RapidTabChangesShowOnlyLatestNativePage) {
  alg::OutputPanel panel;
  panel.resize(760, 420);
  panel.show();
  ASSERT_TRUE(QTest::qWaitForWindowExposed(&panel));
  auto* tabs = panel.findChild<QTabWidget*>(QStringLiteral("outputTabs"));
  auto* runPage = panel.findChild<QPlainTextEdit*>(QStringLiteral("runOutputEdit"));
  auto* buildPage = panel.findChild<QPlainTextEdit*>(QStringLiteral("buildOutputEdit"));
  ASSERT_NE(tabs, nullptr);
  ASSERT_NE(runPage, nullptr);
  ASSERT_NE(buildPage, nullptr);
  EXPECT_TRUE(panel.findChildren<QQuickWidget*>().isEmpty());

  for (int i = 0; i < 30; ++i) {
    const int index = i % 2;
    QTest::mouseClick(tabs->tabBar(), Qt::LeftButton, Qt::NoModifier,
                      tabs->tabBar()->tabRect(index).center());
    ASSERT_EQ(tabs->currentIndex(), index);
    EXPECT_EQ(tabs->currentWidget(), index == 0 ? static_cast<QWidget*>(runPage)
                                                : static_cast<QWidget*>(buildPage->parentWidget()));
    EXPECT_EQ(runPage->isVisible(), index == 0);
    EXPECT_EQ(buildPage->isVisible(), index == 1);
  }
}

TEST(OutputPanelInteractionTest, BuildErrorsAndOutputUseNativeWidgets) {
  alg::OutputPanel panel;
  panel.resize(760, 420);
  panel.show();
  ASSERT_TRUE(QTest::qWaitForWindowExposed(&panel));
  auto* tabs = panel.findChild<QTabWidget*>(QStringLiteral("outputTabs"));
  auto* runPage = panel.findChild<QPlainTextEdit*>(QStringLiteral("runOutputEdit"));
  auto* buildPage = panel.findChild<QPlainTextEdit*>(QStringLiteral("buildOutputEdit"));
  auto* errors = panel.findChild<QListView*>(QStringLiteral("errorList"));
  ASSERT_NE(tabs, nullptr);
  ASSERT_NE(runPage, nullptr);
  ASSERT_NE(buildPage, nullptr);
  ASSERT_NE(errors, nullptr);

  alg::BuildResult build;
  build.success = false;
  build.exitCode = 2;
  build.durationMs = 12.5;
  build.stderrData = QByteArrayLiteral("solution.cpp:4:2: error: bad token");
  alg::CompileErrorItem item;
  item.file = QStringLiteral("solution.cpp");
  item.line = 4;
  item.column = 2;
  item.message = QStringLiteral("bad token");
  build.errors = {item};
  panel.showBuildResult(build);
  EXPECT_EQ(tabs->currentIndex(), 1);
  EXPECT_TRUE(buildPage->toPlainText().contains(QStringLiteral("bad token")));
  ASSERT_TRUE(errors->isVisible());
  ASSERT_EQ(errors->model()->rowCount(), 1);

  QSignalSpy errorSpy(&panel, &alg::OutputPanel::errorClicked);
  const QModelIndex first = errors->model()->index(0, 0);
  QTest::mouseClick(errors->viewport(), Qt::LeftButton, Qt::NoModifier,
                    errors->visualRect(first).center());
  ASSERT_EQ(errorSpy.count(), 1);

  panel.showRunning(QStringLiteral("单用例"));
  panel.appendOutput(QStringLiteral("answer = 42\n"));
  EXPECT_EQ(tabs->currentIndex(), 0);
  EXPECT_TRUE(runPage->toPlainText().contains(QStringLiteral("answer = 42")));

  alg::BuildResult success;
  success.success = true;
  panel.showBuildResult(success);
  EXPECT_EQ(errors->model()->rowCount(), 0);
  EXPECT_FALSE(errors->isVisible());
}

TEST(OutputPanelInteractionTest, TabAndButtonAcceptExampleWithoutOverwritingInput) {
  alg::OutputPanel panel;
  panel.resize(760, 420);
  panel.show();
  ASSERT_TRUE(QTest::qWaitForWindowExposed(&panel));

  auto* input = panel.findChild<QPlainTextEdit*>(QStringLiteral("customInputEdit"));
  auto* button = panel.findChild<QPushButton*>(QStringLiteral("useExampleButton"));
  auto* hint = panel.findChild<QLabel*>(QStringLiteral("exampleHint"));
  ASSERT_NE(input, nullptr);
  ASSERT_NE(button, nullptr);
  ASSERT_NE(hint, nullptr);
  EXPECT_FALSE(button->isEnabled());

  const QString first = QStringLiteral("nums = [2,7,11,15]\ntarget = 9");
  alg::ProblemDetail detail;
  detail.sampleTestCase = QStringLiteral("fallback = true");
  detail.examples = {{first, QStringLiteral("[0,1]")},
                     {QStringLiteral("nums = [3,2,4]\ntarget = 6"), QStringLiteral("[1,2]")}};
  panel.setProblemExample(detail);
  EXPECT_EQ(input->placeholderText(), first);
  EXPECT_TRUE(button->isEnabled());
  EXPECT_TRUE(hint->isVisible());

  QTest::keyClick(input, Qt::Key_Tab);
  EXPECT_EQ(input->toPlainText(), first);
  EXPECT_EQ(panel.customInput(), first);
  EXPECT_FALSE(button->isEnabled());

  panel.setCustomInput(QStringLiteral("value = 42"));
  input->moveCursor(QTextCursor::End);
  QTest::keyClick(input, Qt::Key_Tab);
  EXPECT_EQ(input->toPlainText(), QStringLiteral("value = 42\t"));
  EXPECT_FALSE(button->isEnabled());

  // 空白字符也视为已有内容，Tab 只执行普通编辑，不用示例覆盖。
  panel.setCustomInput(QStringLiteral(" "));
  input->moveCursor(QTextCursor::End);
  QTest::keyClick(input, Qt::Key_Tab);
  EXPECT_EQ(input->toPlainText(), QStringLiteral(" \t"));

  panel.setCustomInput(QString());
  ASSERT_TRUE(button->isEnabled());
  QTest::mouseClick(button, Qt::LeftButton);
  EXPECT_EQ(input->toPlainText(), first);
}

TEST(OutputPanelInteractionTest, ExampleFollowsProblemAndHandlesMissingData) {
  alg::OutputPanel panel;
  panel.resize(760, 420);
  panel.show();
  ASSERT_TRUE(QTest::qWaitForWindowExposed(&panel));

  auto* input = panel.findChild<QPlainTextEdit*>(QStringLiteral("customInputEdit"));
  auto* button = panel.findChild<QPushButton*>(QStringLiteral("useExampleButton"));
  auto* hint = panel.findChild<QLabel*>(QStringLiteral("exampleHint"));
  ASSERT_NE(input, nullptr);
  ASSERT_NE(button, nullptr);
  ASSERT_NE(hint, nullptr);

  alg::ProblemDetail fallback;
  fallback.sampleTestCase = QStringLiteral("root = [1,null,2]");
  panel.setProblemExample(fallback);
  EXPECT_EQ(input->placeholderText(), fallback.sampleTestCase);
  EXPECT_TRUE(button->isEnabled());

  panel.setCustomInput(QStringLiteral("保留我的输入"));
  alg::ProblemDetail next;
  next.sampleTestCase = QStringLiteral("旧兜底不应优先");
  next.examples = {{QStringLiteral("s = \"leetcode\""), QStringLiteral("0")},
                   {QStringLiteral("s = \"abb\""), QStringLiteral("1")}};
  panel.setProblemExample(next);
  EXPECT_EQ(panel.customInput(), QStringLiteral("保留我的输入"));
  EXPECT_EQ(input->placeholderText(), QStringLiteral("s = \"leetcode\""));
  EXPECT_FALSE(button->isEnabled());

  panel.setCustomInput(QString());
  QTest::keyClick(input, Qt::Key_Tab);
  EXPECT_EQ(input->toPlainText(), QStringLiteral("s = \"leetcode\""));

  panel.setExampleInput(QStringLiteral(" \n"));
  panel.setCustomInput(QString());
  EXPECT_FALSE(button->isEnabled());
  EXPECT_FALSE(hint->isVisible());
  EXPECT_NE(input->placeholderText(), QStringLiteral(" \n"));
  QTest::keyClick(input, Qt::Key_Tab);
  EXPECT_EQ(input->toPlainText(), QStringLiteral("\t"));
  EXPECT_TRUE(panel.customInput().isEmpty());
}

TEST(OutputPanelInteractionTest, SelectsMultipleExamplesAndClearsInputSafely) {
  alg::OutputPanel panel;
  panel.resize(760, 420);
  panel.show();
  ASSERT_TRUE(QTest::qWaitForWindowExposed(&panel));

  auto* input = panel.findChild<QPlainTextEdit*>(QStringLiteral("customInputEdit"));
  auto* combo = panel.findChild<QComboBox*>(QStringLiteral("exampleComboBox"));
  auto* fill = panel.findChild<QPushButton*>(QStringLiteral("useExampleButton"));
  auto* clear = panel.findChild<QPushButton*>(QStringLiteral("clearInputButton"));
  auto* mode = panel.findChild<QLabel*>(QStringLiteral("customInputLabel"));
  ASSERT_NE(input, nullptr);
  ASSERT_NE(combo, nullptr);
  ASSERT_NE(fill, nullptr);
  ASSERT_NE(clear, nullptr);
  ASSERT_NE(mode, nullptr);
  EXPECT_FALSE(clear->isEnabled());
  EXPECT_TRUE(mode->text().contains(QStringLiteral("批量运行全部用例")));

  alg::ProblemDetail detail;
  detail.examples = {{QStringLiteral("first = 1\n"), QStringLiteral("1")},
                     {QStringLiteral("第二组 = 2"), QStringLiteral("2")}};
  panel.setProblemExample(detail);
  ASSERT_EQ(combo->count(), 2);
  EXPECT_TRUE(combo->isVisible());
  combo->setCurrentIndex(1);
  EXPECT_EQ(input->placeholderText(), QStringLiteral("第二组 = 2"));
  EXPECT_TRUE(input->toPlainText().isEmpty());

  QTest::keyClick(input, Qt::Key_Tab);
  EXPECT_EQ(panel.customInputDraft(), QStringLiteral("第二组 = 2"));
  EXPECT_TRUE(mode->text().contains(QStringLiteral("单用例运行")));
  EXPECT_TRUE(clear->isEnabled());
  EXPECT_FALSE(fill->isEnabled());

  QTest::mouseClick(clear, Qt::LeftButton);
  EXPECT_TRUE(panel.customInputDraft().isEmpty());
  EXPECT_FALSE(clear->isEnabled());
  EXPECT_TRUE(fill->isEnabled());
  EXPECT_TRUE(input->hasFocus());
  panel.fillExampleInput(0);
  EXPECT_EQ(panel.customInputDraft(), QStringLiteral("first = 1\n"));
  panel.fillExampleInput(1);
  EXPECT_EQ(panel.customInputDraft(), QStringLiteral("first = 1\n"));

  const QString rawDraft = QStringLiteral("第一行\n第二行 \n\n");
  panel.setCustomInput(rawDraft);
  EXPECT_EQ(panel.customInputDraft(), rawDraft);
  panel.fillExampleInput(99);
  EXPECT_EQ(panel.customInputDraft(), rawDraft);
  panel.setCustomInput(QStringLiteral(" \n"));
  EXPECT_EQ(panel.customInputDraft(), QStringLiteral(" \n"));
  EXPECT_TRUE(mode->text().contains(QStringLiteral("批量运行全部用例")));
  EXPECT_FALSE(fill->isEnabled());
}

TEST(OutputPanelInteractionTest, LoadingKeepsDraftButDisablesStaleExamples) {
  alg::OutputPanel panel;
  panel.resize(760, 420);
  panel.show();
  ASSERT_TRUE(QTest::qWaitForWindowExposed(&panel));

  auto* input = panel.findChild<QPlainTextEdit*>(QStringLiteral("customInputEdit"));
  auto* combo = panel.findChild<QComboBox*>(QStringLiteral("exampleComboBox"));
  auto* fill = panel.findChild<QPushButton*>(QStringLiteral("useExampleButton"));
  auto* hint = panel.findChild<QLabel*>(QStringLiteral("exampleHint"));
  ASSERT_NE(input, nullptr);
  ASSERT_NE(combo, nullptr);
  ASSERT_NE(fill, nullptr);
  ASSERT_NE(hint, nullptr);

  alg::ProblemDetail detail;
  detail.examples = {{QStringLiteral("old = 1"), QStringLiteral("1")},
                     {QStringLiteral("old = 2"), QStringLiteral("2")}};
  panel.setProblemExample(detail);
  panel.setCustomInput(QStringLiteral("尚未保存的草稿 \n"));
  panel.beginProblemLoading();

  EXPECT_EQ(panel.customInputDraft(), QStringLiteral("尚未保存的草稿 \n"));
  EXPECT_EQ(input->placeholderText(), QStringLiteral("当前题示例加载中…"));
  EXPECT_FALSE(combo->isVisible());
  EXPECT_FALSE(fill->isEnabled());
  EXPECT_FALSE(hint->isVisible());
  panel.fillExampleInput(0);
  EXPECT_EQ(panel.customInputDraft(), QStringLiteral("尚未保存的草稿 \n"));

  panel.finishProblemLoading();
  EXPECT_EQ(panel.customInputDraft(), QStringLiteral("尚未保存的草稿 \n"));
  EXPECT_NE(input->placeholderText(), QStringLiteral("当前题示例加载中…"));
  EXPECT_FALSE(fill->isEnabled());

  panel.beginProblemLoading();
  EXPECT_EQ(input->placeholderText(), QStringLiteral("当前题示例加载中…"));
  panel.setProblemExample(detail);
  EXPECT_TRUE(combo->isVisible());
  EXPECT_EQ(panel.customInputDraft(), QStringLiteral("尚未保存的草稿 \n"));
  EXPECT_FALSE(fill->isEnabled());
}

TEST(ProblemDetailInteractionTest, ExampleActionsKeepInputIndexAndExpectedOutput) {
  alg::ProblemDetailPanel panel;
  panel.resize(540, 680);
  panel.show();
  ASSERT_TRUE(QTest::qWaitForWindowExposed(&panel));

  alg::ProblemDetail detail;
  detail.frontendId = QStringLiteral("1");
  detail.title = QStringLiteral("Two Sum");
  detail.titleSlug = QStringLiteral("two-sum");
  detail.examples = {{QStringLiteral("first = 1"), QStringLiteral("[0,1]")},
                     {QStringLiteral("第二组 = 2"), QStringLiteral("[1,2]")}};
  auto* model = panel.findChild<alg::ProblemDetailModel*>();
  auto* browser = panel.findChild<QTextBrowser*>(QStringLiteral("problemDetailBrowser"));
  auto* title = panel.findChild<QLabel*>(QStringLiteral("detailTitle"));
  ASSERT_NE(model, nullptr);
  ASSERT_NE(browser, nullptr);
  ASSERT_NE(title, nullptr);
  EXPECT_TRUE(panel.findChildren<QQuickWidget*>().isEmpty());
  panel.showDetail(detail);
  QCoreApplication::processEvents();

  EXPECT_TRUE(model->hasDetail());
  EXPECT_EQ(model->examples().size(), 2);
  EXPECT_EQ(title->text(), QStringLiteral("#1  Two Sum"));
  EXPECT_TRUE(browser->toPlainText().contains(QStringLiteral("first = 1")));
  EXPECT_TRUE(browser->toPlainText().contains(QStringLiteral("第二组 = 2")));
  EXPECT_TRUE(browser->toHtml().contains(QStringLiteral("algoide://fill-example/1")));
  EXPECT_TRUE(browser->toHtml().contains(QStringLiteral("algoide://add-example-case/1")));

  QSignalSpy fillSpy(&panel, &alg::ProblemDetailPanel::exampleFillRequested);
  emit browser->anchorClicked(QUrl(QStringLiteral("algoide://fill-example/1")));
  ASSERT_EQ(fillSpy.count(), 1);
  EXPECT_EQ(fillSpy.takeFirst().at(0).toInt(), 1);

  QGuiApplication::clipboard()->setText(QStringLiteral("sentinel"));
  panel.copyExampleInput(1);
  EXPECT_EQ(QGuiApplication::clipboard()->text(), QStringLiteral("第二组 = 2"));
  panel.copyExampleInput(-1);
  panel.copyExampleInput(2);
  EXPECT_EQ(QGuiApplication::clipboard()->text(), QStringLiteral("第二组 = 2"));

  QVector<alg::ProblemExample> added;
  QObject::connect(&panel, &alg::ProblemDetailPanel::exampleCaseRequested, &panel,
                   [&added](const alg::ProblemExample& example) { added << example; });
  panel.addExampleCase(1);
  ASSERT_EQ(added.size(), 1);
  EXPECT_EQ(added.first().input, QStringLiteral("第二组 = 2"));
  EXPECT_EQ(added.first().output, QStringLiteral("[1,2]"));
  panel.fillExampleInput(2);
  panel.addExampleCase(-1);
  EXPECT_EQ(fillSpy.count(), 0);
  EXPECT_EQ(added.size(), 1);
}

TEST(SmoothWidgetsTest, ButtonsKeepActionsIconsAndDisabledState) {
  alg::theme::setMode(alg::theme::Mode::Dark);
  alg::SmoothButton button(QStringLiteral("Run"));
  button.setObjectName(QStringLiteral("primaryButton"));
  button.resize(120, 36);
  button.show();
  ASSERT_TRUE(QTest::qWaitForWindowExposed(&button));
  QSignalSpy clicked(&button, &QPushButton::clicked);
  QTest::mouseClick(&button, Qt::LeftButton);
  EXPECT_EQ(clicked.count(), 1);
  const QImage enabled = button.grab().toImage();
  ASSERT_FALSE(enabled.isNull());
  button.setEnabled(false);
  const QImage disabled = button.grab().toImage();
  EXPECT_TRUE(enabled != disabled);
  QTest::mouseClick(&button, Qt::LeftButton);
  EXPECT_EQ(clicked.count(), 1);

  alg::SmoothToolButton tool;
  QAction action(QIcon::fromTheme(QStringLiteral("media-playback-start")), QStringLiteral("Test"),
                 &tool);
  tool.setDefaultAction(&action);
  tool.resize(100, 36);
  QSignalSpy triggered(&action, &QAction::triggered);
  QTest::mouseClick(&tool, Qt::LeftButton);
  EXPECT_EQ(triggered.count(), 1);
  action.setEnabled(false);
  EXPECT_FALSE(tool.isEnabled());
}

TEST(SmoothWidgetsTest, LineEditKeepsCursorSelectionAndPasswordMask) {
  alg::SmoothLineEdit edit;
  edit.setEchoMode(QLineEdit::Password);
  edit.resize(220, 32);
  edit.show();
  ASSERT_TRUE(QTest::qWaitForWindowExposed(&edit));
  edit.setFocus();
  QTest::keyClicks(&edit, "secret");
  EXPECT_EQ(edit.text(), QStringLiteral("secret"));
  EXPECT_NE(edit.displayText(), edit.text());
  QTest::keyClick(&edit, Qt::Key_A, Qt::ControlModifier);
  EXPECT_EQ(edit.selectedText(), QStringLiteral("secret"));
  EXPECT_TRUE(edit.hasSelectedText());
  QTest::keyClick(&edit, Qt::Key_End);
  QTest::keyClicks(&edit, "abc");
  EXPECT_EQ(edit.text(), QStringLiteral("secretabc"));
  EXPECT_FALSE(edit.grab().toImage().isNull());
}

TEST(SmoothWidgetsTest, MenuKeepsActionsAndAccountWidget) {
  alg::SmoothMenu menu;
  auto* account = new QLabel(QStringLiteral("Account"), &menu);
  auto* header = new QWidgetAction(&menu);
  header->setDefaultWidget(account);
  header->setEnabled(false);
  menu.addAction(header);
  menu.addSeparator();
  QAction* first = menu.addAction(QStringLiteral("Alpha"));
  menu.addAction(QStringLiteral("Beta"));
  QSignalSpy triggered(first, &QAction::triggered);
  menu.popup(QPoint(40, 40));
  QTRY_VERIFY_WITH_TIMEOUT(menu.isVisible(), 1000);
  QTest::keyClick(&menu, Qt::Key_Down);
  EXPECT_EQ(menu.activeAction(), first);
  const QImage selected = menu.grab().toImage();
  EXPECT_FALSE(selected.isNull());
  QTest::keyClick(&menu, Qt::Key_Down);
  const QImage next = menu.grab().toImage();
  EXPECT_TRUE(selected != next);
  QTest::keyClick(&menu, Qt::Key_Up);
  QTest::keyClick(&menu, Qt::Key_Return);
  EXPECT_EQ(triggered.count(), 1);
  EXPECT_EQ(menu.findChild<QLabel*>(), account);
  menu.close();
}

TEST(SmoothWidgetsTest, BannerAndCompletionKeepBehavior) {
  QWidget host;
  host.resize(520, 240);
  host.show();
  ASSERT_TRUE(QTest::qWaitForWindowExposed(&host));
  alg::ErrorBanner banner(&host);
  banner.showToast(QStringLiteral("Visible message"), 0);
  ASSERT_TRUE(banner.isVisible());
  EXPECT_FALSE(banner.grab().toImage().isNull());
  banner.showToast(QStringLiteral("Temporary"), 1);
  QTRY_VERIFY_WITH_TIMEOUT(!banner.isVisible(), 2000);

  QPlainTextEdit editor;
  editor.setPlainText(QStringLiteral("one\ntwo"));
  QTextCursor cursor = editor.textCursor();
  cursor.movePosition(QTextCursor::Start);
  editor.setTextCursor(cursor);
  alg::CompletionPopup popup(&editor);
  alg::editor::CompletionCandidate candidate;
  candidate.display = QStringLiteral("vector");
  candidate.text = QStringLiteral("vector");
  candidate.kind = QStringLiteral("type");
  candidate.detail = QStringLiteral("STL");
  popup.setCandidates({candidate}, 3);
  popup.selectFirst();
  popup.resize(280, 36);
  popup.show();
  QTRY_VERIFY_WITH_TIMEOUT(popup.isVisible(), 1000);
  EXPECT_TRUE(popup.hasCandidates());
  EXPECT_EQ(popup.currentText(), QStringLiteral("vector"));
  EXPECT_FALSE(popup.grab().toImage().isNull());
  QTest::keyClick(&popup, Qt::Key_Down);
  EXPECT_EQ(editor.textCursor().blockNumber(), 1);

  auto* list = popup.findChild<QListView*>(QStringLiteral("completionList"));
  ASSERT_NE(list, nullptr);
  QSignalSpy accepted(&popup, &alg::CompletionPopup::candidateAccepted);
  QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier,
                    list->visualRect(list->model()->index(0, 0)).center());
  EXPECT_EQ(accepted.count(), 1);
  popup.hide();
}

TEST(SmoothWidgetsTest, FrameClipsOnlyItsOuterGeometry) {
  alg::SmoothFrame frame;
  frame.setSurface(alg::theme::bg1(), alg::theme::bg3(), 12);
  frame.setClipToShape(true);
  frame.resize(200, 120);
  frame.show();
  ASSERT_TRUE(QTest::qWaitForWindowExposed(&frame));
  EXPECT_FALSE(frame.mask().isEmpty());
  EXPECT_EQ(frame.mask().boundingRect(), frame.rect());
  EXPECT_TRUE(frame.mask().contains(frame.rect().center()));
  EXPECT_FALSE(frame.mask().contains(QPoint(0, 0)));
  // 隐藏窗口可能延迟投递 Resize；按用户实际可见时的几何校验更新。
  frame.resize(160, 100);
  QCoreApplication::processEvents();
  EXPECT_EQ(frame.mask().boundingRect(), frame.rect());
  frame.setClipToShape(false);
  EXPECT_TRUE(frame.mask().isEmpty());
}

}  // namespace
