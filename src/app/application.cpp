#include "app/application.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QStandardPaths>

#include <memory>

#include "common/error_codes.h"
#include "common/session.h"
#include "core/compiler_service.h"
#include "core/problem_cache.h"
#include "core/problem_service.h"
#include "core/runner_engine.h"
#include "core/session_import.h"
#include "core/session_manager.h"
#include "core/test_engine.h"
#include "core/toolchain_manager.h"
#include "core/workspace_manager.h"
#include "infra/callback_server.h"
#include "infra/log_service.h"
#include "infra/network_client.h"
#include "infra/process_engine.h"
#include "infra/secure_storage.h"
#include "infra/sqlite_store.h"
#include "infra/task_executor.h"
#include "providers/leetcode/leetcode_api_spec.h"
#include "providers/leetcode/leetcode_client.h"
#include "providers/leetcode/leetcode_provider.h"
#include "providers/leetcode/leetcode_session_manager.h"
#include "ui/code_editor_view.h"
#include "ui/error_banner.h"
#include "ui/login_widget.h"
#include "ui/main_window.h"
#include "ui/output_panel.h"
#include "ui/problem_detail_panel.h"
#include "ui/problems_panel.h"
#include "ui/session_dialog.h"
#include "ui/test_panel.h"
#include "ui/toolchain_overlay.h"

int Application::run(int argc, char* argv[]) {
  QApplication app(argc, argv);
  QApplication::setApplicationName("AlgoIDE");
  QApplication::setApplicationVersion("0.1.0");
  QApplication::setOrganizationName("AlgoIDE");

  QCommandLineParser parser;
  parser.setApplicationDescription("AlgoIDE — 安装即用的算法练习 IDE（V0.1 MVP）");
  parser.addHelpOption();
  parser.addVersionOption();
  parser.process(app);

  LogService::init(QDir(app.applicationDirPath()).filePath("logs"));

  // 加载主题（深色瑞士风，src/resources/theme.qss）
  QFile themeFile(":/resources/theme.qss");
  if (themeFile.open(QIODevice::ReadOnly))
    app.setStyleSheet(QString::fromUtf8(themeFile.readAll()));
  else
    LOG_WARN("theme.qss 未找到，使用默认样式");

  // ===== 组合根装配（TDD 6.12.4 顺序）=====
  // SqliteStore → SecureStorage → SessionManager → NetworkClient →
  // LeetCodeProvider → ProblemCache → ProblemService → CallbackServer/SessionImport
  alg::SqliteStore store;
  if (!store.open(alg::SqliteStore::defaultPath()))
    LOG_WARN("数据库不可用：题目缓存与会话持久化将失效");

  alg::SecureStorage secureStorage;
  alg::SessionManager sessionManager(&secureStorage, &store);
  if (!sessionManager.restore()) LOG_INFO("未恢复已保存会话（首次启动或会话已清除）");

  alg::NetworkClient networkClient;
  networkClient.setCookieProvider([&sessionManager]() { return sessionManager.sessionCookie(); });
  alg::lc::LeetCodeProvider provider(&networkClient, alg::lc::Site::Cn);
  alg::ProblemCache problemCache(&store);
  alg::ProblemService problemService(&provider, &problemCache);
  alg::CallbackServer callbackServer;
  alg::SessionImport sessionImport(&callbackServer, &sessionManager, &provider);

  // WebEngine 登录 PoC（TDD 6.1.2）：独立 QNAM 环境 + 内嵌浏览器登录
  alg::lc::LeetCodeClient webClient;
  alg::lc::LeetCodeSessionManager webSessionManager(&webClient);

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

  MainWindow window;
  // 挂载 WebEngine 视图容器（惰性创建 Profile/View），供 LoginWidget 展示登录页
  window.loginWidget()->attachWebView(webSessionManager.webContainer());
  window.show();
  window.setSessionStatus(sessionManager.username());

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

  // 选题 → 创建/复用工作区 → 载入编辑器与用例
  auto currentWorkspace = std::make_shared<alg::Workspace>();
  QVector<QString> expectedOutputs;
  const auto readExpectedOutputs = [](const QString& dir) {
    QVector<QString> outputs;
    QDir d(dir);
    const QStringList files = d.entryList({QStringLiteral("*.out")}, QDir::Files, QDir::Name);
    for (const QString& name : files) {
      QFile file(d.filePath(name));
      if (file.open(QIODevice::ReadOnly)) outputs << QString::fromUtf8(file.readAll()).trimmed();
    }
    return outputs;
  };
  QObject::connect(
      &problemService, &alg::ProblemService::detailReady, &app,
      [&](const alg::ProblemDetail& detail) {
        *currentWorkspace = workspaceManager.createWorkspace(detail);
        window.editor()->loadWorkspace(workspaceManager.solutionPath(*currentWorkspace));
        expectedOutputs = readExpectedOutputs(workspaceManager.testsDir(*currentWorkspace));
        window.testPanel()->setCaseCount(expectedOutputs.size());
      });

  // 错误横幅：网络失败提示 + 立即重试（TDD 6.10）
  QObject::connect(
      &problemService, &alg::ProblemService::networkFailed, window.errorBanner(),
      [&window](int errorCode) {
        if (errorCode == static_cast<int>(alg::err::Code::SessionExpired))
          window.errorBanner()->showError(MainWindow::tr("登录已过期，请重新登录"));
        else
          window.errorBanner()->showError(MainWindow::tr("网络请求失败，已展示本地缓存内容"));
      });
  QObject::connect(window.errorBanner(), &alg::ErrorBanner::retryRequested, &problemService,
                   &alg::ProblemService::refreshList);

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
  const auto startRun = [&](alg::RunMode mode, const QByteArray& stdinData) {
    if (!currentWorkspace->isValid()) {
      window.errorBanner()->showError(MainWindow::tr("请先选择一道题目"));
      return;
    }
    window.editor()->save();
    pendingRun->mode = mode;
    pendingRun->stdinData = stdinData;
    compilerService.build(currentWorkspace->path);
  };
  QObject::connect(&compilerService, &alg::CompilerService::compileFinished, &app,
                   [&](const alg::BuildResult& build) {
                     if (!currentWorkspace->isValid()) return;
                     if (!build.success) {
                       window.outputPanel()->showBuildResult(build);
                       return;
                     }
                     runnerEngine.run(currentWorkspace->path + QStringLiteral("/build/main.exe"),
                                      currentWorkspace->path, pendingRun->stdinData,
                                      pendingRun->mode,
                                      currentWorkspace->mode == QStringLiteral("manual"));
                   });
  QObject::connect(&runnerEngine, &alg::RunnerEngine::runFinished, &app,
                   [&](const alg::RunResult& run) {
                     window.outputPanel()->showRunResult(run);
                     if (pendingRun->mode == alg::RunMode::Test)
                       testEngine.runAll(run, expectedOutputs);
                   });
  QObject::connect(
      &testEngine, &alg::TestEngine::finished, &app,
      [&](QVector<alg::TestResult> results) { window.testPanel()->setResults(results); });
  QObject::connect(&window, &MainWindow::runRequested, &app,
                   [&](const QString& input) { startRun(alg::RunMode::Run, input.toUtf8()); });
  QObject::connect(&window, &MainWindow::testRequested, &app,
                   [&]() { startRun(alg::RunMode::Test, QByteArray()); });
  QObject::connect(window.outputPanel(), &alg::OutputPanel::errorClicked, window.editor(),
                   &alg::CodeEditorView::locateError);

  // 登录链路（TDD 6.1 / 6.12.3）
  // 任一请求 401/403 → 会话失效：清本地登录态并弹窗重新登录。
  QObject::connect(&networkClient, &alg::NetworkClient::sessionExpiredDetected, &sessionManager,
                   &alg::SessionManager::markSessionExpired);
  QObject::connect(&window, &MainWindow::loginRequested, window.sessionDialog(), &QDialog::open);
  QObject::connect(&window, &MainWindow::logoutRequested, &app,
                   [&window, &sessionManager, &webSessionManager]() {
                     sessionManager.clearSession();
                     webSessionManager.logout();
                     window.setSessionStatus(QString());
                   });
  QObject::connect(window.sessionDialog(), &alg::SessionDialog::browserImportRequested,
                   &sessionImport, &alg::SessionImport::start);
  QObject::connect(window.sessionDialog(), &alg::SessionDialog::rawImportRequested, &sessionImport,
                   &alg::SessionImport::importRaw);
  QObject::connect(window.sessionDialog(), &alg::SessionDialog::cancelRequested, &sessionImport,
                   &alg::SessionImport::cancel);
  QObject::connect(&sessionImport, &alg::SessionImport::browserRequested,
                   [](const QUrl& url) { QDesktopServices::openUrl(url); });
  QObject::connect(window.sessionDialog(), &alg::SessionDialog::openSiteRequested, []() {
    QDesktopServices::openUrl(QUrl(QStringLiteral("https://leetcode.cn")));
  });
  QObject::connect(&sessionImport, &alg::SessionImport::finished,
                   [&window, &sessionManager, &problemService](bool ok, const QString& error) {
                     window.sessionDialog()->onImportFinished(ok, error);
                     if (ok) {
                       window.setSessionStatus(sessionManager.username());
                       problemService.refreshList();
                     }
                   });
  QObject::connect(&sessionManager, &alg::SessionManager::sessionExpired, [&window]() {
    window.setSessionStatus(QString());
    window.errorBanner()->showError(MainWindow::tr("登录已过期，请重新登录"));
    window.sessionDialog()->open();
  });

  // WebEngine 登录 PoC 装配（登录 → Cookie → 认证请求 → 状态/错误 → LoginWidget）
  QObject::connect(&window, &MainWindow::webLoginRequested, &app, [&window, &webSessionManager]() {
    webSessionManager.startLogin();
    window.loginWidget()->open();
  });
  QObject::connect(window.loginWidget(), &alg::ui::LoginWidget::connectRequested,
                   &webSessionManager, &alg::lc::LeetCodeSessionManager::startLogin);
  QObject::connect(window.loginWidget(), &alg::ui::LoginWidget::logoutRequested, &app,
                   [&window, &sessionManager, &webSessionManager]() {
                     sessionManager.clearSession();
                     webSessionManager.logout();
                     window.setSessionStatus(QString());
                   });
  QObject::connect(window.loginWidget(), &alg::ui::LoginWidget::retryRequested, &webSessionManager,
                   &alg::lc::LeetCodeSessionManager::refreshSession);
  QObject::connect(
      &webSessionManager, &alg::lc::LeetCodeSessionManager::stateChanged, &app,
      [&window](alg::lc::LoginState state) { window.loginWidget()->setLoginState(state); });
  QObject::connect(&webSessionManager, &alg::lc::LeetCodeSessionManager::userInfoChanged, &app,
                   [&window](const QString& username) {
                     window.loginWidget()->setUsername(username);
                     window.setSessionStatus(username);
                   });
  QObject::connect(&webSessionManager, &alg::lc::LeetCodeSessionManager::loginFailed,
                   window.loginWidget(), &alg::ui::LoginWidget::showError);
  QObject::connect(&webSessionManager, &alg::lc::LeetCodeSessionManager::networkError,
                   window.loginWidget(), &alg::ui::LoginWidget::showError);
  QObject::connect(&webSessionManager, &alg::lc::LeetCodeSessionManager::sessionExpired, &app,
                   [&window]() {
                     window.setSessionStatus(QString());
                     window.loginWidget()->setLoginState(alg::lc::LoginState::SessionExpired);
                   });

  // 启动时异步校验恢复的会话（等价 vscode-leetcode 的 getLoginStatus）：
  // 有效 → 回填用户名；401/403 → 清除并提示；网络不可达 → 保留本地登录态。
  if (sessionManager.hasValidSession()) {
    auto* validationWatcher = new QFutureWatcher<alg::Session>(&app);
    QObject::connect(validationWatcher, &QFutureWatcher<alg::Session>::finished, &app,
                     [&window, &sessionManager, validationWatcher]() {
                       const alg::Session session = validationWatcher->result();
                       validationWatcher->deleteLater();
                       if (session.valid) {
                         if (!session.username.isEmpty()) window.setSessionStatus(session.username);
                         return;
                       }
                       if (session.errorCode == static_cast<int>(alg::err::Code::Network)) {
                         LOG_WARN("启动会话校验失败：网络不可达，保留本地登录态");
                         return;
                       }
                       sessionManager.clearSession();
                       window.setSessionStatus(QString());
                       window.errorBanner()->showError(MainWindow::tr("登录已过期，请重新登录"));
                     });
    validationWatcher->setFuture(provider.validateSession());
  }

  // 启动拉取
  problemService.refreshList();

  return app.exec();
}
