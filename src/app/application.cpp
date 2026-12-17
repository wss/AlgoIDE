#include "app/application.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QIcon>
#include <QLocale>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTimer>
#include <QUrl>

#ifdef Q_OS_WIN
#include <windows.h>
#include <psapi.h>
#endif

#include <memory>
#include <functional>

#include "common/error_codes.h"
#include "algoide_version.h"
#include "core/compiler_service.h"
#include "core/debugger_service.h"
#include "core/problem_cache.h"
#include "core/problem_service.h"
#include "core/runner_engine.h"
#include "core/settings_service.h"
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
#include "ui/debug_panel.h"
#include "ui/error_banner.h"
#include "ui/login_widget.h"
#include "ui/log_panel.h"
#include "ui/main_window.h"
#include "ui/output_panel.h"
#include "ui/problem_detail_panel.h"
#include "ui/problems_panel.h"
#include "ui/about_dialog.h"
#include "ui/settings_dialog.h"
#include "ui/submit_panel.h"
#include "ui/test_panel.h"
#include "ui/theme_palette.h"
#include "ui/theme_style.h"
#include "ui/toolchain_overlay.h"

namespace {

// AC-08 测量基线：记录启动耗时与进程工作集，便于验收时对照 ≤5s / ≤200MB 目标。
void logStartupMetrics(const QElapsedTimer& timer) {
  LOG_INFO("startup ready in {} ms", timer.elapsed());
#ifdef Q_OS_WIN
  PROCESS_MEMORY_COUNTERS_EX pmc{};
  if (GetProcessMemoryInfo(GetCurrentProcess(),
                           reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
    LOG_INFO("process working set: {:.1f} MB", pmc.WorkingSetSize / 1024.0 / 1024.0);
  }
#endif
}

// 磁盘空间检查（PRD 25.5 / AC-09，审计 M7）：写盘任务（编译/运行/提交）前检查，
// 工作区盘剩余 < 500MB 时气泡提示并拒绝任务，避免写入失败。
bool hasEnoughDiskSpace(const QString& path, QString* message) {
  const QStorageInfo info(path);
  if (info.isValid() && info.bytesAvailable() >= 0 && info.bytesAvailable() < 500LL * 1024 * 1024) {
    if (message)
      *message = QObject::tr("磁盘剩余空间不足（%1 可用，需至少 500 MB），任务已暂停。"
                             "请清理缓存或日志后重试。")
                     .arg(QLocale().formattedDataSize(info.bytesAvailable()));
    return false;
  }
  return true;
}

}  // namespace

int Application::run(int argc, char* argv[]) {
  QApplication app(argc, argv);
  QApplication::setApplicationName("AlgoIDE");
  QApplication::setApplicationVersion(QStringLiteral(ALGOIDE_VERSION_STRING));
  QApplication::setOrganizationName("AlgoIDE");

  // 主题 QSS 位于静态库 algoide_ui 的 qrc 中；显式初始化保证链接器不裁剪资源对象
  //（M4 修复：此前 exe 内资源路径与 qrc 前缀不匹配，QSS 未生效回退默认样式）
  Q_INIT_RESOURCE(resources);

  QCommandLineParser parser;
  parser.setApplicationDescription(
      QStringLiteral("AlgoIDE — 安装即用的算法练习 IDE（%1）")
          .arg(QLatin1String(ALGOIDE_VERSION_STRING)));
  parser.addHelpOption();
  parser.addVersionOption();
  parser.process(app);

  QElapsedTimer startupTimer;
  startupTimer.start();

  LogService::init(QString());  // 空 = %APPDATA%/AlgoIDE/logs 默认（审计 M12，PRD 25.4）

  // ===== 组合根装配（TDD 6.12.4 顺序）=====
  // SqliteStore → SettingsService → SecureStorage → NetworkClient → LeetCodeSessionManager(WebEngine) →
  // LeetCodeProvider → ProblemCache → ProblemService → 编译/运行/测试引擎
  alg::SqliteStore store;
  if (!store.open(alg::SqliteStore::defaultPath()))
    LOG_WARN("数据库不可用：题目缓存与会话持久化将失效");

  // 用户设置（TDD 6.11 / PRD FR-12）：主题持久化需在任何 UI 创建前应用
  alg::SettingsService settings(&store);

  // 加载主题（深色瑞士风默认；浅色见 theme_light.qss / 视图菜单；设置页持久化）
  alg::theme::applyApplicationTheme(
      app, settings.themeMode() == QLatin1String("light") ? alg::theme::Mode::Light
                                                          : alg::theme::Mode::Dark);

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
  problemCache.setListFreshnessMinutes(settings.listFreshnessHours() * 60);  // 审计 F10：设置页可调
  alg::ProblemService problemService(&provider, &problemCache);

  // M3：提交与判题闭环（TDD 6.9）
  alg::SubmissionService submissionService(&provider, &store);
  submissionService.setPollConfig(settings.judgeFastPollMs(), settings.judgePollIntervalMs(),
                                  settings.judgeMaxRetries());  // 设置页可调（TDD 6.9 / 6.11）

  // M2：工具链 → 工作区 → 编译/运行/测试
  alg::ToolchainManager toolchainManager;
  alg::ProcessEngine processEngine;
  alg::TaskExecutor taskExecutor;
  const QString workspaceRoot =
      QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) +
      QStringLiteral("/AlgoIDE/workspaces");
  alg::WorkspaceManager workspaceManager(&store, workspaceRoot);
  alg::CompilerService compilerService(&toolchainManager, &processEngine, &taskExecutor);
  compilerService.setTimeoutMs(settings.compileTimeoutMs());  // 设置页可调（TDD 6.11）
  alg::DebuggerService debuggerService(&toolchainManager);
  alg::RunnerEngine runnerEngine(&processEngine);
  runnerEngine.setTimeoutMs(settings.runTimeoutMs());  // 设置页可调（TDD 6.11）
  alg::TestEngine testEngine;

  // 编辑器插件系统（TDD 6.13）：声明先于 MainWindow，保证插件 DLL 生命周期长于
  // 编辑器（编辑器析构时才销毁插件创建的高亮器对象）。
  alg::editor::PluginManager pluginManager;

  MainWindow window;
  // 注意：不再启动即挂载 WebEngine 视图容器。WebEngine 按需惰性创建
  // （TDD 6.1.2 优化）：启动 restore 校验走 QNAM，恢复成功则整个运行期零
  // WebEngine 占用；仅当用户实际打开登录页（connectRequested/retryRequested
  // 的接线中）才创建并嵌入容器，登录成功/登出/失效即整体销毁。
  window.restoreLayoutState(settings.uiLayoutState());
  window.show();
  window.setSessionStatus(webSessionManager.username());
  window.editor()->setEditable(false);  // 未选题：编辑器只读（审计 D4）

  const auto applyAppearance = [&settings, &window]() {
    if (auto* qapp = qobject_cast<QApplication*>(QCoreApplication::instance())) {
      QFont appFont = qapp->font();
      appFont.setPointSize(settings.ideFontPointSize());
      qapp->setFont(appFont);
    }
    window.editor()->applyAppearance(settings.editorFontPointSize(), settings.editorFgColor());
  };
  applyAppearance();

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

  auto currentWorkspace = std::make_shared<alg::Workspace>();
  const auto saveInputDraft = [&]() {
    if (!currentWorkspace->isValid()) return;
    if (!workspaceManager.saveCustomInput(*currentWorkspace,
                                          window.outputPanel()->customInputDraft()))
      LOG_WARN("custom input draft save failed: {}", currentWorkspace->path.toStdString());
  };
  // 自动保存（PRD 8.2：默认每 1 分钟一次，去抖重计时；间隔设置页可调，判脏不空写）
  QTimer autosaveTimer;
  autosaveTimer.setSingleShot(true);
  autosaveTimer.setInterval(settings.autosaveIntervalSec() * 1000);
  QObject::connect(&autosaveTimer, &QTimer::timeout, &app,
                   [&window, saveInputDraft]() {
                     window.editor()->saveIfModified();
                     saveInputDraft();
                   });
  QObject::connect(&window, &MainWindow::layoutSaveRequested, &window,
                   [&window, saveInputDraft]() {
                     window.editor()->saveIfModified();
                     saveInputDraft();
                   });
  // 上下文对象是被捕获的定时器而非 app：定时器先于窗口析构时自动断开连接，
  // 避免高亮器销毁引发迟到的 textEdited 后访问已析构的 QTimer。
  QObject::connect(window.editor(), &alg::CodeEditorView::textEdited, &autosaveTimer,
                   [&autosaveTimer]() { autosaveTimer.start(); });
  QObject::connect(window.outputPanel(), &alg::OutputPanel::customInputEdited, &autosaveTimer,
                   [&autosaveTimer]() { autosaveTimer.start(); });

  // 主窗口布局：拖动/显隐/移动/缩放去抖保存；关闭时立即落库，避免最后状态丢失。
  QTimer layoutSaveTimer;
  layoutSaveTimer.setSingleShot(true);
  layoutSaveTimer.setInterval(400);
  const auto saveLayout = [&window, &settings]() {
    settings.setUiLayoutState(window.layoutState());
  };
  QObject::connect(&layoutSaveTimer, &QTimer::timeout, &app, saveLayout);
  QObject::connect(&window, &MainWindow::layoutChanged, &layoutSaveTimer,
                   [&layoutSaveTimer]() { layoutSaveTimer.start(); });
  QObject::connect(&window, &MainWindow::layoutSaveRequested, &layoutSaveTimer,
                   [&layoutSaveTimer, saveLayout]() {
                     layoutSaveTimer.stop();
                     saveLayout();
                   });

  // 信号连接（TDD 6.12.3）
  auto selectedProblemSlug = std::make_shared<QString>();
  QObject::connect(&problemService, &alg::ProblemService::listReady, window.problemsPanel(),
                   [&window](alg::ProblemListPage page) {
                     // 列表面板只消费题目数组（totalNum 已隐式含于行数）
                     window.problemsPanel()->setProblems(page.problems);
                   });
  QObject::connect(&problemService, &alg::ProblemService::detailReady, window.detailPanel(),
                   &alg::ProblemDetailPanel::showDetail);
  QObject::connect(&problemService, &alg::ProblemService::detailReady, window.outputPanel(),
                   &alg::OutputPanel::setProblemExample);
  QObject::connect(window.problemsPanel(), &alg::ProblemsPanel::problemSelected, &problemService,
                   [&window, selectedProblemSlug, &problemService](const QString& slug) {
                     *selectedProblemSlug = slug;
                     // 先进入加载态再 openProblem：缓存命中可能同步发出 detailReady。
                     window.outputPanel()->beginProblemLoading();
                     // 详情验证通过前始终禁用旧工作区操作；会员题不会收到 detailReady。
                     window.setProblemSelected(false);
                     window.editor()->setEditable(false);
                     problemService.openProblem(slug);
                   });
  QObject::connect(&problemService, &alg::ProblemService::paidContentBlocked, &app,
                   [&window](const QString& slug) {
                     window.setProblemSelected(false);
                     window.editor()->setEditable(false);
                     window.outputPanel()->finishProblemLoading();
                     window.errorBanner()->showToast(
                         MainWindow::tr("会员题详情仅在官方页面提供，正在打开浏览器"));
                     QDesktopServices::openUrl(
                         QUrl(alg::lc::siteBaseUrl(alg::lc::Site::Cn) +
                              QStringLiteral("/problems/") + slug + QStringLiteral("/")));
                   });
  // 题目面板手动刷新（PRD 8.1；审计 H3：手动刷新强制重拉，不走 24h 新鲜缓存短路）
  QObject::connect(window.problemsPanel(), &alg::ProblemsPanel::refreshRequested, &app,
                   [&problemService]() { problemService.refreshList(true); });
  // 全量拉取进度（审计 M8）：面板头部显示进度文案
  QObject::connect(&problemService, &alg::ProblemService::listProgress, window.problemsPanel(),
                   &alg::ProblemsPanel::showListProgress);

  // 选题 → 创建/复用工作区 → 载入编辑器与用例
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
        // 选题前：保存旧题代码与输入草稿 + 取消在途判题轮询（审计 M2 / M6）
        window.editor()->saveIfModified();
        saveInputDraft();
        submissionService.cancel();
        debuggerService.stop();
        window.editor()->setDebugLine(0);
        *currentWorkspace = workspaceManager.createWorkspace(detail);
        window.editor()->loadWorkspace(workspaceManager.solutionPath(*currentWorkspace));
        window.outputPanel()->setCustomInput(
            workspaceManager.loadCustomInput(*currentWorkspace));
        window.editor()->setEditable(true);
        window.editor()->setWorkspaceDirty(false);
        // Manual Mode 横幅（TDD 6.4.5：通用驱动，结果可能不精确）
        window.setManualModeBanner(currentWorkspace->mode == QStringLiteral("manual"));
        reloadCases();
        // 提交历史跟随工作区刷新（TDD 6.9：历史可在提交面板查看）
        window.submitPanel()->setHistory(
            submissionService.loadHistory(workspaceManager.workspaceDbId(detail.frontendId)));
        *selectedProblemSlug = detail.titleSlug;
        window.setProblemSelected(true);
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
  QObject::connect(window.detailPanel(), &alg::ProblemDetailPanel::exampleFillRequested,
                   window.outputPanel(), &alg::OutputPanel::fillExampleInput);
  QObject::connect(window.detailPanel(), &alg::ProblemDetailPanel::exampleCaseRequested, &app,
                   [&](const alg::ProblemExample& example) {
                     if (!currentWorkspace->isValid() || example.input.trimmed().isEmpty()) return;
                     alg::TestCase toSave;
                     toSave.file = workspaceManager.nextCaseFile(*currentWorkspace);
                     toSave.input = example.input;
                     toSave.expectedOutput = example.output;
                     toSave.enabled = true;
                     toSave.source = QStringLiteral("custom");
                     if (!workspaceManager.saveCase(*currentWorkspace, toSave)) {
                       window.errorBanner()->showToast(MainWindow::tr("用例保存失败"));
                       return;
                     }
                     reloadCases();
                     window.activateBottomTab(MainWindow::BottomTab::Test,
                                              MainWindow::FocusPolicy::FocusPanel);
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
                     window.outputPanel()->finishProblemLoading();
                     if (errorCode == static_cast<int>(alg::err::Code::SessionExpired)) {
                       window.errorBanner()->showToast(MainWindow::tr("登录已过期，请重新登录"));
                       return;
                     }
                     window.errorBanner()->showToast(
                         MainWindow::tr("网络请求失败，已展示本地缓存内容"));
                     window.setNetworkErrorActive(true);
                   });
  // 账号下拉「立即重试」：强制重拉（审计 H3：不走新鲜缓存短路，真正联网）
  QObject::connect(&window, &MainWindow::networkRetryRequested, &app,
                   [&problemService]() { problemService.refreshList(true); });
  QObject::connect(&problemService, &alg::ProblemService::listReady, &window,
                   [&window](const alg::ProblemListPage&) { window.setNetworkErrorActive(false); });

  // 工具链状态 → 状态栏 + 遮罩（TDD 6.10）
  const auto applyToolchain = [&window, &processEngine](const alg::ToolchainInfo& info) {
    // 当前工具链同时决定编译器、运行程序及调试目标的 DLL 搜索目录。
    processEngine.setRuntimePath(info.binDir);
    window.setDebugAvailable(!info.debuggerPath.isEmpty());
    if (info.status == alg::ToolchainStatus::Ready) {
      window.setToolchainStatus(MainWindow::tr("工具链：g++ %1").arg(info.version));
      // 审计 D13：状态栏固定展示工具链名（C++17 · MinGW-w64 g++ x.y）
      window.setToolchainName(
          MainWindow::tr("MinGW-w64 g++ %1").arg(info.version));
      window.toolchainOverlay()->hide();
    } else {
      window.setToolchainStatus(MainWindow::tr("工具链：不可用"));
      window.setToolchainName(MainWindow::tr("MinGW-w64（未检测到）"));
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
    bool compileOnly = false;  // 仅编译（FR-07 Build 动作，Ctrl+B）
    bool debug = false;        // 调试编译 → main_debug.exe + gdb
  };
  auto pendingRun = std::make_shared<PendingRun>();
  std::function<void()> startDebug;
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
    QString diskMsg;
    if (!hasEnoughDiskSpace(currentWorkspace->path, &diskMsg)) {
      window.errorBanner()->showToast(diskMsg);
      return;
    }
    window.editor()->saveIfModified();
    if (mode == alg::RunMode::Run && !window.editor()->breakpoints().isEmpty() &&
        !toolchainManager.debuggerPath().isEmpty()) {
      pendingRun->stdinData = stdinData;
      startDebug();
      return;
    }
    debuggerService.stop();
    pendingRun->mode = mode;
    pendingRun->stdinData = stdinData;
    pendingRun->compileOnly = false;
    pendingRun->debug = false;
    LOG_INFO("start run: mode={} workspace={} stdin={} bytes",
             mode == alg::RunMode::Run ? "run" : "test", currentWorkspace->path.toStdString(),
             stdinData.size());
    window.setStatusBusy(true);
    window.activateBottomTab(MainWindow::BottomTab::Output, MainWindow::FocusPolicy::KeepEditor);
    window.outputPanel()->showCompiling();
    if (mode == alg::RunMode::Test)
      window.testPanel()->showProgress(MainWindow::tr("编译中…（本地测试）"));
    compilerService.build(currentWorkspace->path);
  };
  // M3：提交前自动本地测试的挂起标记 + 执行提交（TDD 6.9 / 9.4）
  auto pendingSubmitAfterTest = std::make_shared<bool>(false);
  const auto performSubmit = [&]() {
    if (!currentWorkspace->isValid() || *selectedProblemSlug != currentWorkspace->titleSlug ||
        problemService.isPaidOnly(currentWorkspace->titleSlug)) {
      window.errorBanner()->showToast(MainWindow::tr("当前题目不可提交，请选择一道非会员题"));
      return;
    }
    QString diskMsg;
    if (!hasEnoughDiskSpace(currentWorkspace->path, &diskMsg)) {
      window.errorBanner()->showToast(diskMsg);
      return;
    }
    window.editor()->saveIfModified();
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
                     window.activateBottomTab(MainWindow::BottomTab::Output,
                                             MainWindow::FocusPolicy::KeepEditor);
                     window.outputPanel()->showBuildResult(build);
                     if (!build.success) {
                       window.setStatusBusy(false);
                       // 提交前自动本地测试被编译失败打断 → 取消本次提交
                       if (*pendingSubmitAfterTest) {
                         *pendingSubmitAfterTest = false;
                         window.errorBanner()->showToast(
                             MainWindow::tr("编译失败，已取消本次提交"));
                       }
                       return;
                     }
                     if (pendingRun->compileOnly) {  // 仅编译：到此为止（Ctrl+B）
                       window.setStatusBusy(false);
                       return;
                     }
                     if (pendingRun->debug) {
                       window.setStatusBusy(false);
                       window.activateBottomTab(MainWindow::BottomTab::Debug,
                                               MainWindow::FocusPolicy::KeepEditor);
                       debuggerService.start(
                           currentWorkspace->path,
                           currentWorkspace->path + QStringLiteral("/build/main_debug.exe"),
                           window.editor()->breakpoints(), pendingRun->stdinData);
                       window.outputPanel()->beginDebugOutput();
                       return;
                     }
                     if (pendingRun->mode == alg::RunMode::Test) {
                       window.activateBottomTab(MainWindow::BottomTab::Test,
                                               MainWindow::FocusPolicy::KeepEditor);
                       window.testPanel()->showProgress(MainWindow::tr("测试中…"));
                     } else {
                       window.activateBottomTab(MainWindow::BottomTab::Output,
                                               MainWindow::FocusPolicy::KeepEditor);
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
                     if (pendingRun->mode == alg::RunMode::Test) {
                       window.activateBottomTab(MainWindow::BottomTab::Test,
                                               MainWindow::FocusPolicy::KeepEditor);
                     } else {
                       window.activateBottomTab(MainWindow::BottomTab::Output,
                                               MainWindow::FocusPolicy::KeepEditor);
                     }
                     window.outputPanel()->showRunResult(run, runModeText());
                     window.setStatusBusy(false);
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
        window.activateBottomTab(MainWindow::BottomTab::Test,
                                 MainWindow::FocusPolicy::KeepEditor);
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
          if (ret != QMessageBox::Yes) {
            window.focusEditor();
            return;
          }
        }
        window.activateBottomTab(MainWindow::BottomTab::Submit,
                                 MainWindow::FocusPolicy::KeepEditor);
        performSubmit();
      });
  QObject::connect(&window, &MainWindow::runRequested, &app,
                   [&](const QString& input) { startRun(alg::RunMode::Run, input.toUtf8()); });
  QObject::connect(&window, &MainWindow::testRequested, &app,
                   [&]() { startRun(alg::RunMode::Test, QByteArray()); });
  // 仅编译（FR-07 Build，Ctrl+B）：保存 → 编译 → 展示结果，不运行
  QObject::connect(&window, &MainWindow::compileRequested, &app, [&]() {
    if (!currentWorkspace->isValid()) {
      window.errorBanner()->showToast(MainWindow::tr("请先选择一道题目"));
      return;
    }
    QString diskMsg;
    if (!hasEnoughDiskSpace(currentWorkspace->path, &diskMsg)) {
      window.errorBanner()->showToast(diskMsg);
      return;
    }
    window.editor()->saveIfModified();
    debuggerService.stop();
    pendingRun->mode = alg::RunMode::Run;
    pendingRun->compileOnly = true;
    pendingRun->debug = false;
    LOG_INFO("start compile only: workspace={}", currentWorkspace->path.toStdString());
    window.setStatusBusy(true);
    window.activateBottomTab(MainWindow::BottomTab::Output, MainWindow::FocusPolicy::KeepEditor);
    window.outputPanel()->showCompiling();
    compilerService.build(currentWorkspace->path);
  });
  startDebug = [&]() {
    if (debuggerService.state() == alg::DebugState::Stopped) {
      debuggerService.cont();
      return;
    }
    if (debuggerService.state() == alg::DebugState::Running ||
        debuggerService.state() == alg::DebugState::Starting) {
      return;
    }
    if (!currentWorkspace->isValid()) {
      window.errorBanner()->showToast(MainWindow::tr("请先选择一道题目"));
      return;
    }
    if (toolchainManager.debuggerPath().isEmpty()) {
      window.errorBanner()->showToast(MainWindow::tr("未找到 gdb.exe，请确认 MinGW 工具链完整"));
      return;
    }
    QString diskMsg;
    if (!hasEnoughDiskSpace(currentWorkspace->path, &diskMsg)) {
      window.errorBanner()->showToast(diskMsg);
      return;
    }
    window.editor()->saveIfModified();
    if (pendingRun->stdinData.isEmpty())
      pendingRun->stdinData = window.outputPanel()->customInput().toUtf8();
    if (pendingRun->stdinData.isEmpty()) {
      const QVector<alg::TestCase> cases = workspaceManager.loadCases(*currentWorkspace);
      for (const alg::TestCase& c : cases) {
        if (!c.enabled) continue;
        pendingRun->stdinData = c.input.toUtf8();
        break;
      }
    }
    pendingRun->mode = alg::RunMode::Run;
    pendingRun->compileOnly = false;
    pendingRun->debug = true;
    LOG_INFO("start debug compile: workspace={}", currentWorkspace->path.toStdString());
    window.setStatusBusy(true);
    window.activateBottomTab(MainWindow::BottomTab::Debug, MainWindow::FocusPolicy::KeepEditor);
    window.debugPanel()->setStatusText(MainWindow::tr("正在以 -g -O0 编译调试版本…"));
    window.outputPanel()->showCompiling();
    compilerService.build(currentWorkspace->path, QStringLiteral("c++17"),
                          QStringLiteral("-g -O0 -pipe"), QStringLiteral("build/main_debug.exe"));
  };
  QObject::connect(&window, &MainWindow::debugRequested, &app, [&]() { startDebug(); });
  QObject::connect(window.debugPanel(), &alg::DebugPanel::startRequested, &app,
                   [&]() { startDebug(); });
  QObject::connect(window.debugPanel(), &alg::DebugPanel::continueRequested, &app,
                   [&]() { debuggerService.cont(); });
  QObject::connect(window.debugPanel(), &alg::DebugPanel::pauseRequested, &app,
                   [&]() { debuggerService.pause(); });
  QObject::connect(window.debugPanel(), &alg::DebugPanel::stopRequested, &app,
                   [&]() { debuggerService.stop(); });
  QObject::connect(window.debugPanel(), &alg::DebugPanel::stepOverRequested, &app,
                   [&]() { debuggerService.stepOver(); });
  QObject::connect(window.debugPanel(), &alg::DebugPanel::stepIntoRequested, &app,
                   [&]() { debuggerService.stepInto(); });
  QObject::connect(window.debugPanel(), &alg::DebugPanel::stepOutRequested, &app,
                   [&]() { debuggerService.stepOut(); });
  QObject::connect(window.debugPanel(), &alg::DebugPanel::frameSelected, &app,
                   [&](int level) { debuggerService.selectFrame(level); });
  QObject::connect(window.debugPanel(), &alg::DebugPanel::watchAdded, &app,
                   [&](const QString& expr) { debuggerService.addWatch(expr); });
  QObject::connect(window.debugPanel(), &alg::DebugPanel::watchRemoved, &app,
                   [&](int index) { debuggerService.removeWatch(index); });
  QObject::connect(&debuggerService, &alg::DebuggerService::stateChanged, window.debugPanel(),
                   &alg::DebugPanel::setState);
  QObject::connect(&debuggerService, &alg::DebuggerService::stateChanged, &window,
                   &MainWindow::setDebugState);
  QObject::connect(&debuggerService, &alg::DebuggerService::stackChanged, window.debugPanel(),
                   &alg::DebugPanel::setStack);
  QObject::connect(&debuggerService, &alg::DebuggerService::localsChanged, window.debugPanel(),
                   &alg::DebugPanel::setLocals);
  QObject::connect(&debuggerService, &alg::DebuggerService::watchesChanged, window.debugPanel(),
                   &alg::DebugPanel::setWatches);
  QObject::connect(&debuggerService, &alg::DebuggerService::stoppedAt, &app,
                   [&](const QString& file, int line, const QString& reason) {
                     const bool inSolution =
                         file.contains(QLatin1String("solution.cpp"), Qt::CaseInsensitive);
                     window.editor()->setDebugLine(inSolution ? line : 0);
                     window.debugPanel()->setStatusText(
                         MainWindow::tr("已暂停：%1  %2:%3").arg(reason, file).arg(line));
                     window.activateBottomTab(MainWindow::BottomTab::Debug,
                                             MainWindow::FocusPolicy::KeepEditor);
                   });
  QObject::connect(&debuggerService, &alg::DebuggerService::sessionEnded, &app, [&]() {
    window.editor()->setDebugLine(0);
    window.debugPanel()->setState(alg::DebugState::Idle);
    window.setDebugState(alg::DebugState::Idle);
  });
  QObject::connect(&debuggerService, &alg::DebuggerService::failed, &app,
                   [&](const QString& message) {
                     window.errorBanner()->showToast(message);
                     window.debugPanel()->setStatusText(message);
                   });
  QObject::connect(&debuggerService, &alg::DebuggerService::inferiorOutput, &app,
                   [&](const QString& text) { window.outputPanel()->appendOutput(text); });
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
      window.activateBottomTab(MainWindow::BottomTab::Submit,
                               MainWindow::FocusPolicy::KeepEditor);
      performSubmit();
      return;
    }
    *pendingSubmitAfterTest = true;
    startRun(alg::RunMode::Test, QByteArray());
  };
  QObject::connect(&window, &MainWindow::submitRequested, &app, submitFlow);
  // Submit 面板内的提交按钮走同一条链路（M4 接线修复：此前该按钮无响应）
  QObject::connect(window.submitPanel(), &alg::SubmitPanel::submitRequested, &app, submitFlow);
  // P1：提交/判题 Busy 与面板状态共用同一状态机（展示 ≠ 抢焦点）
  QObject::connect(
      &submissionService, &alg::SubmissionService::stateChanged, &app,
      [&window](alg::SubmissionService::State state) {
        window.submitPanel()->setState(state);
        const bool busy = state == alg::SubmissionService::State::Submitting ||
                          state == alg::SubmissionService::State::Waiting;
        window.setStatusBusy(busy);
        if (busy) {
          window.activateBottomTab(MainWindow::BottomTab::Submit,
                                   MainWindow::FocusPolicy::KeepEditor);
        }
      });
  // 审计 M5：历史行点击 → 回读完整记录（含源码快照）→ 详情视图
  QObject::connect(window.submitPanel(), &alg::SubmitPanel::historyRecordRequested, &app,
                   [&submissionService, &window](int id) {
                     if (const auto rec = submissionService.loadRecord(id))
                       window.submitPanel()->showHistoryDetail(*rec);
                   });
  QObject::connect(
      &submissionService, &alg::SubmissionService::resultReady, &app,
      [&](const alg::SubmissionRecord& record) {
        window.activateBottomTab(MainWindow::BottomTab::Submit,
                                 MainWindow::FocusPolicy::KeepEditor);
        window.submitPanel()->showResult(record);
        window.submitPanel()->setHistory(submissionService.loadHistory(record.workspaceId));
        // P1：成功只写面板，不弹 toast；超时保留一条提示
        if (record.status == QLatin1String("Timeout")) {
          window.errorBanner()->showToast(MainWindow::tr("判题超时，记录已保留在本地"));
        }
      });
  QObject::connect(&submissionService, &alg::SubmissionService::errorOccurred, &app,
                   [&window](int errorCode, const QString& message) {
                     // 提交失败：SubmitPanel 内联为主；toast 仅作兜底可见性
                     window.activateBottomTab(MainWindow::BottomTab::Submit,
                                             MainWindow::FocusPolicy::KeepEditor);
                     window.submitPanel()->showError(errorCode, message);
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
  QObject::connect(&window, &MainWindow::profileRequested, &app, [&webSessionManager]() {
    const QString slug = webSessionManager.userSlug();
    if (slug.isEmpty()) return;
    QDesktopServices::openUrl(QUrl(alg::lc::siteBaseUrl(webSessionManager.site()) +
                                   QStringLiteral("/u/") + slug + QStringLiteral("/")));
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
                   [&window](const QString& username, const QString& avatarUrl,
                             const QString& userSlug) {
                     window.loginWidget()->setUsername(username);
                     window.setSessionStatus(username, avatarUrl, userSlug);
                     window.setNetworkStatus(QString());  // 校验成功 → 网络恢复
                   });
  // 登录成功 → 关登录窗 + 气泡提示 + 题库快路径刷新（刷 ✅、补新题，不再全量分页）
  QObject::connect(&webSessionManager, &alg::lc::LeetCodeSessionManager::loginSucceeded, &app,
                   [&window, &webSessionManager, &problemService]() {
                     window.loginWidget()->hide();
                     const QString user = webSessionManager.username();
                     window.errorBanner()->showToast(
                         user.isEmpty() ? MainWindow::tr("登录成功")
                                        : MainWindow::tr("登录成功 · %1").arg(user));
                     problemService.refreshList(true);
                   });
  // 启动恢复：网络不可达但本地会话保留 → 回显上次用户名 + 离线标记（AC-02 离线口径，审计 C#9）
  QObject::connect(&webSessionManager, &alg::lc::LeetCodeSessionManager::restoredOffline, &app,
                   [&window](const QString& username) { window.setSessionOffline(username); });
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
  // 失效清除 / 网络不可达保留本地状态 + restoredOffline 回显）
  webSessionManager.restore();

  // 设置与日志入口（PRD FR-12 / TDD 6.11）：设置页保存后重载运行时值
  QObject::connect(&window, &MainWindow::settingsRequested, &app, [&]() {
    alg::SettingsDialog dialog(&settings, &window);
    QObject::connect(&dialog, &alg::SettingsDialog::openLogsRequested, &app, []() {
      const QString dir = LogService::logDir();
      if (!dir.isEmpty()) QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
    });
    QObject::connect(&dialog, &alg::SettingsDialog::settingsSaved, &app, [&]() {
      autosaveTimer.setInterval(settings.autosaveIntervalSec() * 1000);
      problemCache.setListFreshnessMinutes(settings.listFreshnessHours() * 60);
      submissionService.setPollConfig(settings.judgeFastPollMs(), settings.judgePollIntervalMs(),
                                      settings.judgeMaxRetries());
      compilerService.setTimeoutMs(settings.compileTimeoutMs());
      runnerEngine.setTimeoutMs(settings.runTimeoutMs());
      // 主题：设置页改动即时生效
      if (auto* qapp = qobject_cast<QApplication*>(QCoreApplication::instance())) {
        alg::theme::applyApplicationTheme(
            *qapp, settings.themeMode() == QLatin1String("light") ? alg::theme::Mode::Light
                                                                  : alg::theme::Mode::Dark);
      }
      window.onThemeApplied();
      applyAppearance();
    });
    dialog.setModal(true);
    dialog.exec();
  });
  QObject::connect(&window, &MainWindow::openLogsRequested, &app, []() {
    const QString dir = LogService::logDir();
    if (!dir.isEmpty()) QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
  });
  QObject::connect(&window, &MainWindow::openWorkspaceRequested, &app, [&]() {
    if (!currentWorkspace->isValid()) {
      window.errorBanner()->showToast(MainWindow::tr("请先从左侧选择一道题目"));
      return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(currentWorkspace->path));
  });
  QObject::connect(&window, &MainWindow::aboutRequested, &app, [&window]() {
    alg::AboutDialog dialog(QString::fromUtf8(ALGOIDE_VERSION_STRING), &window, 0);
    dialog.exec();
  });
  // 视图菜单主题切换 → 持久化（下次启动生效）
  QObject::connect(&window, &MainWindow::themeChanged, &app,
                   [&settings](int mode) {
                     settings.setThemeMode(mode == static_cast<int>(alg::theme::Mode::Light)
                                               ? QStringLiteral("light")
                                               : QStringLiteral("dark"));
                   });

  // 启动拉取
  problemService.refreshList();

  logStartupMetrics(startupTimer);  // AC-08 基线：启动耗时 + 工作集

  return app.exec();
}
