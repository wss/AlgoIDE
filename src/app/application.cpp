#include "app/application.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QStandardPaths>
#include <QTimer>

#include <memory>

#include "common/error_codes.h"
#include "core/compiler_service.h"
#include "core/problem_cache.h"
#include "core/problem_service.h"
#include "core/runner_engine.h"
#include "core/submission_service.h"
#include "core/test_engine.h"
#include "core/toolchain_manager.h"
#include "core/workspace_manager.h"
#include "infra/log_service.h"
#include "infra/network_client.h"
#include "infra/process_engine.h"
#include "infra/secure_storage.h"
#include "infra/sqlite_store.h"
#include "infra/task_executor.h"
#include "plugins/plugin_manager.h"
#include "providers/leetcode/leetcode_api_spec.h"
#include "providers/leetcode/leetcode_client.h"
#include "providers/leetcode/leetcode_cookie.h"
#include "providers/leetcode/leetcode_provider.h"
#include "providers/leetcode/leetcode_session_manager.h"
#include "ui/code_editor_view.h"
#include "ui/error_banner.h"
#include "ui/login_widget.h"
#include "ui/log_panel.h"
#include "ui/main_window.h"
#include "ui/output_panel.h"
#include "ui/problem_detail_panel.h"
#include "ui/problems_panel.h"
#include "ui/submit_panel.h"
#include "ui/test_panel.h"
#include "ui/theme_palette.h"
#include "ui/theme_style.h"
#include "ui/toolchain_overlay.h"

int Application::run(int argc, char* argv[]) {
  QApplication app(argc, argv);
  QApplication::setApplicationName("AlgoIDE");
  QApplication::setApplicationVersion("0.1.0");
  QApplication::setOrganizationName("AlgoIDE");

  // 主题 QSS 位于静态库 algoide_ui 的 qrc 中；显式初始化保证链接器不裁剪资源对象
  //（M4 修复：此前 exe 内资源路径与 qrc 前缀不匹配，QSS 未生效回退默认样式）
  Q_INIT_RESOURCE(resources);

  QCommandLineParser parser;
  parser.setApplicationDescription("AlgoIDE — 安装即用的算法练习 IDE（V0.1 MVP）");
  parser.addHelpOption();
  parser.addVersionOption();
  parser.process(app);

  LogService::init(QDir(app.applicationDirPath()).filePath("logs"));

  // 加载主题（深色瑞士风默认；浅色见 theme_light.qss / 视图菜单）
  alg::theme::applyApplicationTheme(app, alg::theme::Mode::Dark);

  // 应用图标：硬边方块 + 主实心色块（瑞士风，无外部资产）
  {
    QPixmap icon(64, 64);
    icon.fill(Qt::transparent);
    QPainter painter(&icon);
    painter.setPen(Qt::NoPen);
    painter.setBrush(alg::theme::bg1());
    painter.drawRect(QRectF(4, 4, 56, 56));
    painter.setBrush(alg::theme::solid());
    painter.drawRect(QRectF(22, 22, 20, 20));
    app.setWindowIcon(QIcon(icon));
  }

  // ===== 组合根装配（TDD 6.12.4 顺序）=====
  // SqliteStore → SecureStorage → NetworkClient → LeetCodeSessionManager(WebEngine) →
  // LeetCodeProvider → ProblemCache → ProblemService → 编译/运行/测试引擎
  alg::SqliteStore store;
  if (!store.open(alg::SqliteStore::defaultPath()))
    LOG_WARN("数据库不可用：题目缓存与会话持久化将失效");

  alg::SecureStorage secureStorage;
  alg::NetworkClient networkClient;
  // WebEngine 登录（TDD 6.1 唯一主通道）：状态机 + DPAPI 持久化（Phase 8）+
  // NetworkClient Cookie 注入源（按请求 URL 筛选适用 Cookie）
  alg::lc::LeetCodeClient webClient;
  alg::lc::LeetCodeSessionManager webSessionManager(&webClient, &secureStorage, &store);
  networkClient.setCookieProvider([&webSessionManager](const QUrl& url) {
    return alg::lc::cookieHeader(webSessionManager.cookies(), url);
  });
  // M3：提交接口要求 x-csrftoken 与 Cookie 中 csrftoken 一致（TDD 6.2.1）
  networkClient.setCsrfTokenProvider([&webSessionManager](const QUrl& url) {
    for (const alg::lc::LeetCodeCookie& cookie :
         alg::lc::cookiesForUrl(webSessionManager.cookies(), url)) {
      if (cookie.name == QLatin1String("csrftoken")) return cookie.value.toUtf8();
    }
    return QByteArray();
  });
  alg::lc::LeetCodeProvider provider(&networkClient, alg::lc::Site::Cn);
  alg::ProblemCache problemCache(&store);
  alg::ProblemService problemService(&provider, &problemCache);

  // M3：提交与判题闭环（TDD 6.9）
  alg::SubmissionService submissionService(&provider, &store);

  // M2：工具链 → 工作区 → 编译/运行/测试
  alg::ToolchainManager toolchainManager;
  alg::ProcessEngine processEngine;
  alg::TaskExecutor taskExecutor;
  const QString workspaceRoot =
      QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) +
      QStringLiteral("/AlgoIDE/workspaces");
  alg::WorkspaceManager workspaceManager(&store, workspaceRoot);
  alg::CompilerService compilerService(&toolchainManager, &processEngine, &taskExecutor);
  alg::RunnerEngine runnerEngine(&processEngine);
  alg::TestEngine testEngine;

  // 编辑器插件系统（TDD 6.13）：声明先于 MainWindow，保证插件 DLL 生命周期长于
  // 编辑器（编辑器析构时才销毁插件创建的高亮器对象）。
  alg::editor::PluginManager pluginManager;

  MainWindow window;
  // 注意：不再启动即挂载 WebEngine 视图容器。WebEngine 按需惰性创建
  // （TDD 6.1.2 优化）：启动 restore 校验走 QNAM，恢复成功则整个运行期零
  // WebEngine 占用；仅当用户实际打开登录页（connectRequested/retryRequested
  // 的接线中）才创建并嵌入容器，登录成功/登出/失效即整体销毁。
  window.show();
  window.setSessionStatus(webSessionManager.username());

  // 扫描 <exe>/plugins/editor 加载内置/第三方插件，注入 CodeEditorView（高亮/补全）；
  // 插件缺失仅退化编辑器能力，不影响主链路。
  for (const QString& dir : alg::editor::PluginManager::defaultSearchPaths())
    pluginManager.addSearchPath(dir);
  const int pluginCount = pluginManager.loadAll();
  {
    QStringList pluginInfo;
    for (alg::editor::IEditorPlugin* plugin : pluginManager.plugins())
      pluginInfo << QStringLiteral("已加载插件 %1 v%2（%3）")
                        .arg(plugin->pluginId(), plugin->pluginVersion(),
                             plugin->pluginName());
    for (const QString& error : pluginManager.loadErrors())
      pluginInfo << QStringLiteral("插件加载失败：%1").arg(error);
    pluginInfo << QStringLiteral("插件搜索路径：%1")
                      .arg(alg::editor::PluginManager::defaultSearchPaths().join(QLatin1Char(';')));
    pluginInfo << QStringLiteral("共加载 %1 个编辑器插件").arg(pluginCount);
    window.logPanel()->appendSystemInfo(pluginInfo);
  }
  window.editor()->setPluginManager(&pluginManager);

  // 自动保存（PRD 8.2：默认每 1 分钟一次，去抖重计时）
  QTimer autosaveTimer;
  autosaveTimer.setSingleShot(true);
  autosaveTimer.setInterval(60 * 1000);
  QObject::connect(&autosaveTimer, &QTimer::timeout, &app,
                   [&window]() { window.editor()->save(); });
  QObject::connect(window.editor(), &alg::CodeEditorView::textEdited, &app,
                   [&autosaveTimer]() { autosaveTimer.start(); });

  // 信号连接（TDD 6.12.3）
  QObject::connect(&problemService, &alg::ProblemService::listReady, window.problemsPanel(),
                   [&window](alg::ProblemListPage page) {
                     // 列表面板只消费题目数组（totalNum 已隐式含于行数）
                     window.problemsPanel()->setProblems(page.problems);
                   });
  QObject::connect(&problemService, &alg::ProblemService::detailReady, window.detailPanel(),
                   &alg::ProblemDetailPanel::showDetail);
  QObject::connect(window.problemsPanel(), &alg::ProblemsPanel::problemSelected, &problemService,
                   &alg::ProblemService::openProblem);
  // 题目面板手动刷新（PRD 8.1；离线时回退本地缓存）
  QObject::connect(window.problemsPanel(), &alg::ProblemsPanel::refreshRequested,
                   &problemService, &alg::ProblemService::refreshList);

  // 选题 → 创建/复用工作区 → 载入编辑器与用例
  auto currentWorkspace = std::make_shared<alg::Workspace>();
  QVector<QString> expectedOutputs;
  QVector<QString> expectedCaseIds;
  // 重读用例（tests/ 文件为权威）：回灌面板 + 构建 TestEngine 期望输出（仅启用用例）
  const auto reloadCases = [&]() {
    if (!currentWorkspace->isValid()) return;
    const QVector<alg::TestCase> cases = workspaceManager.loadCases(*currentWorkspace);
    window.testPanel()->setCases(cases);
    expectedOutputs.clear();
    expectedCaseIds.clear();
    for (const alg::TestCase& c : cases) {
      if (!c.enabled) continue;
      expectedOutputs << c.expectedOutput.trimmed();
      expectedCaseIds << c.file;
    }
    LOG_INFO("cases reloaded: total={} enabled={}", cases.size(), expectedOutputs.size());
    window.testPanel()->setCaseCount(expectedOutputs.size());
  };
  QObject::connect(
      &problemService, &alg::ProblemService::detailReady, &app,
      [&](const alg::ProblemDetail& detail) {
        *currentWorkspace = workspaceManager.createWorkspace(detail);
        window.editor()->loadWorkspace(workspaceManager.solutionPath(*currentWorkspace));
        reloadCases();
        // 提交历史跟随工作区刷新（TDD 6.9：历史可在提交面板查看）
        window.submitPanel()->setHistory(
            submissionService.loadHistory(workspaceManager.workspaceDbId(detail.frontendId)));
      });

  // M3：自定义用例管理（PRD 8.5）：面板信号 → WorkspaceManager 落盘 → 回灌用例
  QObject::connect(window.testPanel(), &alg::TestPanel::caseSaveRequested, &app,
                   [&](const alg::TestCase& c) {
                     if (!currentWorkspace->isValid()) return;
                     alg::TestCase toSave = c;
                     if (toSave.file.isEmpty())
                       toSave.file = workspaceManager.nextCaseFile(*currentWorkspace);
                     if (toSave.source.isEmpty()) toSave.source = QStringLiteral("custom");
                     LOG_INFO("case save: file={} enabled={}", toSave.file.toStdString(),
                              toSave.enabled);
                     if (!workspaceManager.saveCase(*currentWorkspace, toSave)) {
                       window.errorBanner()->showToast(MainWindow::tr("用例保存失败"));
                       return;
                     }
                     reloadCases();
                   });
  QObject::connect(window.testPanel(), &alg::TestPanel::caseDeleteRequested, &app,
                   [&](const QString& file) {
                     if (!currentWorkspace->isValid()) return;
                     LOG_INFO("case delete: file={}", file.toStdString());
                     workspaceManager.deleteCase(*currentWorkspace, file);
                     reloadCases();
                   });
  QObject::connect(window.testPanel(), &alg::TestPanel::caseToggleRequested, &app,
                   [&](const QString& file, bool enabled) {
                     if (!currentWorkspace->isValid()) return;
                     LOG_INFO("case toggle: file={} enabled={}", file.toStdString(), enabled);
                     workspaceManager.setCaseEnabled(*currentWorkspace, file, enabled);
                     reloadCases();
                   });

  // 网络失败：短 toast（无重试）+ 账号下拉「立即重试」；Session 过期不走网络重试
  QObject::connect(&problemService, &alg::ProblemService::networkFailed, &app,
                   [&window](int errorCode) {
                     if (errorCode == static_cast<int>(alg::err::Code::SessionExpired)) {
                       window.errorBanner()->showToast(MainWindow::tr("登录已过期，请重新登录"));
                       return;
                     }
                     window.errorBanner()->showToast(
                         MainWindow::tr("网络请求失败，已展示本地缓存内容"));
                     window.setNetworkErrorActive(true);
                   });
  QObject::connect(&window, &MainWindow::networkRetryRequested, &problemService,
                   &alg::ProblemService::refreshList);
  QObject::connect(&problemService, &alg::ProblemService::listReady, &window,
                   [&window](const alg::ProblemListPage&) { window.setNetworkErrorActive(false); });

  // 工具链状态 → 状态栏 + 遮罩（TDD 6.10）
  const auto applyToolchain = [&window](const alg::ToolchainInfo& info) {
    if (info.status == alg::ToolchainStatus::Ready) {
      window.setToolchainStatus(MainWindow::tr("工具链：g++ %1").arg(info.version));
      window.toolchainOverlay()->hide();
    } else {
      window.setToolchainStatus(MainWindow::tr("工具链：不可用"));
      window.toolchainOverlay()->showToolchain(info);
    }
  };
  applyToolchain(toolchainManager.detect());
  QObject::connect(window.toolchainOverlay(), &alg::ToolchainOverlay::retryRequested, &app,
                   [&]() { applyToolchain(toolchainManager.detect()); });
  QObject::connect(window.toolchainOverlay(), &alg::ToolchainOverlay::pathSelected, &app,
                   [&](const QString& gxxPath) {
                     applyToolchain(toolchainManager.detect({QFileInfo(gxxPath).absolutePath()}));
                   });

  // Run / Test 主链路（TDD 6.6 / 6.7 / 6.8）：编译 → 运行 → 展示/比对
  struct PendingRun {
    alg::RunMode mode = alg::RunMode::Run;
    QByteArray stdinData;
  };
  auto pendingRun = std::make_shared<PendingRun>();
  // 运行模式说明（TDD 6.4.2 双模式，输出页头部展示，避免 Run/Test 行为混淆）
  const auto runModeText = [&]() {
    if (pendingRun->mode == alg::RunMode::Run && !pendingRun->stdinData.isEmpty())
      return MainWindow::tr("单用例（自定义输入）");
    if (pendingRun->mode == alg::RunMode::Run)
      return MainWindow::tr("批量（输入框留空 → 运行 tests/*.in 全部用例）");
    return MainWindow::tr("批量（Test → 运行 tests/*.in 全部用例并比对期望输出）");
  };
  const auto startRun = [&](alg::RunMode mode, const QByteArray& stdinData) {
    if (!currentWorkspace->isValid()) {
      window.errorBanner()->showToast(MainWindow::tr("请先选择一道题目"));
      return;
    }
    window.editor()->save();
    pendingRun->mode = mode;
    pendingRun->stdinData = stdinData;
    LOG_INFO("start run: mode={} workspace={} stdin={} bytes",
             mode == alg::RunMode::Run ? "run" : "test", currentWorkspace->path.toStdString(),
             stdinData.size());
    window.outputPanel()->showCompiling();
    compilerService.build(currentWorkspace->path);
  };
  // M3：提交前自动本地测试的挂起标记 + 执行提交（TDD 6.9 / 9.4）
  auto pendingSubmitAfterTest = std::make_shared<bool>(false);
  const auto performSubmit = [&]() {
    if (!currentWorkspace->isValid()) return;
    window.editor()->save();
    QString questionId = currentWorkspace->questionId;
    if (questionId.isEmpty()) {
      // 兼容旧 metadata：从已打开的详情兜底取 questionId
      if (const alg::ProblemDetail* detail =
              problemService.cachedDetail(currentWorkspace->titleSlug)) {
        questionId = detail->questionId;
      }
    }
    if (questionId.isEmpty()) {
      window.errorBanner()->showToast(MainWindow::tr("缺少题目元数据，请重新打开该题目"));
      return;
    }
    alg::Submission s;
    s.titleSlug = currentWorkspace->titleSlug;
    s.questionId = questionId;
    s.code = window.editor()->toPlainText();  // 只提交 solution.cpp（TDD 6.9）
    LOG_INFO("submit: slug={} questionId={} code={} bytes", s.titleSlug.toStdString(),
             s.questionId.toStdString(), s.code.size());
    submissionService.submit(s, currentWorkspace->problemId,
                             workspaceManager.workspaceDbId(currentWorkspace->problemId));
  };
  QObject::connect(&compilerService, &alg::CompilerService::compileFinished, &app,
                   [&](const alg::BuildResult& build) {
                     if (!currentWorkspace->isValid()) return;
                     LOG_INFO("compile finished: success={} exit={} ms={}",
                              build.success, build.exitCode, build.durationMs);
                     // 现代 IDE 风格：无论成败都刷新「编译」页（原始编译器输出 + 错误列表）
                     window.outputPanel()->showBuildResult(build);
                     if (!build.success) {
                       // 提交前自动本地测试被编译失败打断 → 取消本次提交
                       if (*pendingSubmitAfterTest) {
                         *pendingSubmitAfterTest = false;
                         window.errorBanner()->showToast(
                             MainWindow::tr("编译失败，已取消本次提交"));
                       }
                       return;
                     }
                     window.outputPanel()->showRunning(runModeText());
                     runnerEngine.run(currentWorkspace->path + QStringLiteral("/build/main.exe"),
                                      currentWorkspace->path, pendingRun->stdinData,
                                      pendingRun->mode,
                                      currentWorkspace->mode == QStringLiteral("manual"));
                   });
  QObject::connect(&runnerEngine, &alg::RunnerEngine::runFinished, &app,
                   [&](const alg::RunResult& run) {
                     LOG_INFO("run finished: exit={} ms={} timedOut={}", run.exitCode,
                              run.durationMs, run.timedOut);
                     window.outputPanel()->showRunResult(run, runModeText());
                     if (pendingRun->mode == alg::RunMode::Test)
                       testEngine.runAll(run, expectedOutputs, expectedCaseIds);
                   });
  QObject::connect(
      &testEngine, &alg::TestEngine::finished, &app,
      [&](QVector<alg::TestResult> results) {
        int passed = 0;
        for (const alg::TestResult& r : results)
          if (r.passed) ++passed;
        LOG_INFO("test finished: {}/{} passed ({} cases)", passed, results.size(),
                 expectedCaseIds.size());
        window.testPanel()->setResults(results);
        // 提交前自动本地测试（PRD 8.6）：全过直接提交，有失败先确认
        if (!*pendingSubmitAfterTest) return;
        *pendingSubmitAfterTest = false;
        int failed = 0;
        for (const alg::TestResult& r : results)
          if (!r.passed) ++failed;
        if (failed > 0) {
          const auto ret = QMessageBox::question(
              &window, MainWindow::tr("本地测试未全部通过"),
              MainWindow::tr("有 %1 个用例失败，仍要提交吗？").arg(failed));
          if (ret != QMessageBox::Yes) return;
        }
        performSubmit();
      });
  QObject::connect(&window, &MainWindow::runRequested, &app,
                   [&](const QString& input) { startRun(alg::RunMode::Run, input.toUtf8()); });
  QObject::connect(&window, &MainWindow::testRequested, &app,
                   [&]() { startRun(alg::RunMode::Test, QByteArray()); });
  // TestPanel 自带“运行全部用例”按钮走同一条 Test 链路（M3 接线修复）
  QObject::connect(window.testPanel(), &alg::TestPanel::testRequested, &app,
                   [&]() { startRun(alg::RunMode::Test, QByteArray()); });
  QObject::connect(window.outputPanel(), &alg::OutputPanel::errorClicked, window.editor(),
                   &alg::CodeEditorView::locateError);

  // M3：提交链路（TDD 6.9 / 9.4）：Submit → （可选）本地测试 → 提交 → 轮询 → 展示/落库
  const auto submitFlow = [&](bool runTestFirst) {
    if (!currentWorkspace->isValid()) {
      window.errorBanner()->showToast(MainWindow::tr("请先选择一道题目"));
      return;
    }
    const auto state = submissionService.state();
    if (state == alg::SubmissionService::State::Submitting ||
        state == alg::SubmissionService::State::Waiting) {
      return;
    }
    if (!runTestFirst) {
      performSubmit();
      return;
    }
    *pendingSubmitAfterTest = true;
    startRun(alg::RunMode::Test, QByteArray());
  };
  QObject::connect(&window, &MainWindow::submitRequested, &app, submitFlow);
  // Submit 面板内的提交按钮走同一条链路（M4 接线修复：此前该按钮无响应）
  QObject::connect(window.submitPanel(), &alg::SubmitPanel::submitRequested, &app, submitFlow);
  QObject::connect(&submissionService, &alg::SubmissionService::stateChanged,
                   window.submitPanel(), &alg::SubmitPanel::setState);
  QObject::connect(
      &submissionService, &alg::SubmissionService::resultReady, &app,
      [&](const alg::SubmissionRecord& record) {
        window.submitPanel()->showResult(record);
        window.submitPanel()->setHistory(submissionService.loadHistory(record.workspaceId));
        if (record.status == QLatin1String("Timeout")) {
          window.errorBanner()->showToast(MainWindow::tr("判题超时，记录已保留在本地"));
        } else {
          window.errorBanner()->showToast(MainWindow::tr("判题完成：%1").arg(record.status));
        }
      });
  QObject::connect(&submissionService, &alg::SubmissionService::errorOccurred, &app,
                   [&window](int, const QString& message) {
                     window.errorBanner()->showToast(message);
                   });

  // 登录链路（TDD 6.1，唯一主通道：WebEngine 内嵌登录）
  // 任一请求 401/403 → 会话失效：全清本地凭据（内存/WebEngine/Jar/加密存储）并提示重新登录。
  QObject::connect(&networkClient, &alg::NetworkClient::sessionExpiredDetected, &webSessionManager,
                   &alg::lc::LeetCodeSessionManager::handleSessionExpired);
  QObject::connect(&window, &MainWindow::loginRequested, &app, [&window]() {
    // LoginWidget::open 会按状态发出 connectRequested → startLogin，直接嵌入浏览器
    window.loginWidget()->open();
  });
  QObject::connect(&window, &MainWindow::logoutRequested, &app, [&window, &webSessionManager]() {
    webSessionManager.logout();
    window.setSessionStatus(QString());
  });
  QObject::connect(window.loginWidget(), &alg::ui::LoginWidget::connectRequested, &app,
                   [&window, &webSessionManager]() {
                     // 按需创建 WebEngine 并嵌入登录窗（重复触发时 attachWebView 幂等）
                     window.loginWidget()->attachWebView(webSessionManager.webContainer());
                     webSessionManager.startLogin();
                   });
  QObject::connect(window.loginWidget(), &alg::ui::LoginWidget::logoutRequested, &app,
                   [&window, &webSessionManager]() {
                     webSessionManager.logout();
                     window.setSessionStatus(QString());
                   });
  QObject::connect(window.loginWidget(), &alg::ui::LoginWidget::retryRequested, &app,
                   [&window, &webSessionManager]() {
                     if (webSessionManager.cookies().isEmpty()) {
                       // 凭据已全清 → 重新走网页登录（WebEngine 可能已销毁，重建并嵌入）
                       window.loginWidget()->attachWebView(webSessionManager.webContainer());
                       webSessionManager.startLogin();
                     } else {
                       webSessionManager.refreshSession();
                     }
                   });
  QObject::connect(
      &webSessionManager, &alg::lc::LeetCodeSessionManager::stateChanged, &app,
      [&window](alg::lc::LoginState state) { window.loginWidget()->setLoginState(state); });
  QObject::connect(&webSessionManager, &alg::lc::LeetCodeSessionManager::userInfoChanged, &app,
                   [&window](const QString& username) {
                     window.loginWidget()->setUsername(username);
                     window.setSessionStatus(username);
                     window.setNetworkStatus(QString());  // 校验成功 → 网络恢复
                   });
  // 登录成功 → 关登录窗 + 气泡提示 + 刷新题目列表
  QObject::connect(&webSessionManager, &alg::lc::LeetCodeSessionManager::loginSucceeded, &app,
                   [&window, &webSessionManager, &problemService]() {
                     window.loginWidget()->hide();
                     const QString user = webSessionManager.username();
                     window.errorBanner()->showToast(
                         user.isEmpty() ? MainWindow::tr("登录成功")
                                        : MainWindow::tr("登录成功 · %1").arg(user));
                     problemService.refreshList();
                   });
  QObject::connect(&webSessionManager, &alg::lc::LeetCodeSessionManager::loginFailed,
                   window.loginWidget(), &alg::ui::LoginWidget::showError);
  QObject::connect(&webSessionManager, &alg::lc::LeetCodeSessionManager::networkError, &app,
                   [&window](const QString& message) {
                     window.loginWidget()->showError(message);
                     window.setNetworkStatus(MainWindow::tr("网络：不可用"));
                   });
  QObject::connect(&webSessionManager, &alg::lc::LeetCodeSessionManager::sessionExpired, &app,
                   [&window, &webSessionManager]() {
                     window.setSessionStatus(QString());
                     window.errorBanner()->showToast(MainWindow::tr("登录已过期，请重新登录"));
                     // 启动恢复校验判废时不弹窗打扰；运行期 401/403 则自动打开重新登录
                     if (!webSessionManager.isRestoring()) window.loginWidget()->open();
                   });

  // 启动恢复持久化会话（Phase 8，PRD AC-02 重启自动恢复）：
  // 管理器加载加密 Cookie 后去抖执行异步 userStatus 校验（有效回填用户名 /
  // 失效清除 / 网络不可达保留本地状态）
  webSessionManager.restore();

  // 启动拉取
  problemService.refreshList();

  return app.exec();
}
