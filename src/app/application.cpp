#include "app/application.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QStandardPaths>

#include <memory>

#include "common/error_codes.h"
#include "core/compiler_service.h"
#include "core/problem_cache.h"
#include "core/problem_service.h"
#include "core/runner_engine.h"
#include "core/test_engine.h"
#include "core/toolchain_manager.h"
#include "core/workspace_manager.h"
#include "infra/log_service.h"
#include "infra/network_client.h"
#include "infra/process_engine.h"
#include "infra/secure_storage.h"
#include "infra/sqlite_store.h"
#include "infra/task_executor.h"
#include "providers/leetcode/leetcode_api_spec.h"
#include "providers/leetcode/leetcode_client.h"
#include "providers/leetcode/leetcode_cookie.h"
#include "providers/leetcode/leetcode_provider.h"
#include "providers/leetcode/leetcode_session_manager.h"
#include "ui/code_editor_view.h"
#include "ui/error_banner.h"
#include "ui/login_widget.h"
#include "ui/main_window.h"
#include "ui/output_panel.h"
#include "ui/problem_detail_panel.h"
#include "ui/problems_panel.h"
#include "ui/test_panel.h"
#include "ui/theme_palette.h"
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

  // 统一应用调色板：QAbstractScrollArea 视口（编辑器/输出/列表）等不受 QSS
  // background 控制的表面走 palette，保证与 theme.qss 视觉一致
  {
    QPalette pal;
    pal.setColor(QPalette::Window, alg::theme::bg0());
    pal.setColor(QPalette::WindowText, alg::theme::text0());
    pal.setColor(QPalette::Base, alg::theme::bg0());
    pal.setColor(QPalette::AlternateBase, alg::theme::bg1());
    pal.setColor(QPalette::Text, alg::theme::text0());
    pal.setColor(QPalette::Button, alg::theme::bg2());
    pal.setColor(QPalette::ButtonText, alg::theme::text0());
    pal.setColor(QPalette::Highlight, alg::theme::accent());
    pal.setColor(QPalette::HighlightedText, alg::theme::bg0());
    pal.setColor(QPalette::PlaceholderText, alg::theme::text2());
    pal.setColor(QPalette::ToolTipBase, alg::theme::bg1());
    pal.setColor(QPalette::ToolTipText, alg::theme::text0());
    pal.setColor(QPalette::Disabled, QPalette::Text, alg::theme::text2());
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, alg::theme::text2());
    app.setPalette(pal);
  }

  // 应用图标：运行时生成的瑞士风图标（面板色圆角方块 + 强调色圆点），无外部资产
  {
    QPixmap icon(64, 64);
    icon.fill(Qt::transparent);
    QPainter painter(&icon);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(alg::theme::bg2());
    painter.drawRoundedRect(QRectF(4, 4, 56, 56), 12, 12);
    painter.setBrush(alg::theme::accent());
    painter.drawEllipse(QPointF(32, 32), 9, 9);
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
  alg::lc::LeetCodeProvider provider(&networkClient, alg::lc::Site::Cn);
  alg::ProblemCache problemCache(&store);
  alg::ProblemService problemService(&provider, &problemCache);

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
  window.setSessionStatus(webSessionManager.username());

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

  // 登录链路（TDD 6.1，唯一主通道：WebEngine 内嵌登录）
  // 任一请求 401/403 → 会话失效：全清本地凭据（内存/WebEngine/Jar/加密存储）并提示重新登录。
  QObject::connect(&networkClient, &alg::NetworkClient::sessionExpiredDetected, &webSessionManager,
                   &alg::lc::LeetCodeSessionManager::handleSessionExpired);
  QObject::connect(&window, &MainWindow::loginRequested, &app,
                   [&window, &webSessionManager]() {
                     // 失效/网络错误态打开时直接进入重新登录；未登录态等待用户点击连接
                     if (webSessionManager.state() == alg::lc::LoginState::SessionExpired ||
                         webSessionManager.state() == alg::lc::LoginState::NetworkError) {
                       webSessionManager.startLogin();
                     }
                     window.loginWidget()->open();
                   });
  QObject::connect(&window, &MainWindow::logoutRequested, &app,
                   [&window, &webSessionManager]() {
                     webSessionManager.logout();
                     window.setSessionStatus(QString());
                   });
  QObject::connect(window.loginWidget(), &alg::ui::LoginWidget::connectRequested,
                   &webSessionManager, &alg::lc::LeetCodeSessionManager::startLogin);
  QObject::connect(window.loginWidget(), &alg::ui::LoginWidget::logoutRequested, &app,
                   [&window, &webSessionManager]() {
                     webSessionManager.logout();
                     window.setSessionStatus(QString());
                   });
  QObject::connect(window.loginWidget(), &alg::ui::LoginWidget::retryRequested, &app,
                   [&webSessionManager]() {
                     if (webSessionManager.cookies().isEmpty()) {
                       webSessionManager.startLogin();  // 凭据已全清 → 重新走网页登录
                     } else {
                       webSessionManager.refreshSession();
                     }
                   });
  QObject::connect(&webSessionManager, &alg::lc::LeetCodeSessionManager::stateChanged, &app,
                   [&window](alg::lc::LoginState state) {
                     window.loginWidget()->setLoginState(state);
                   });
  QObject::connect(&webSessionManager, &alg::lc::LeetCodeSessionManager::userInfoChanged, &app,
                   [&window](const QString& username) {
                     window.loginWidget()->setUsername(username);
                     window.setSessionStatus(username);
                     window.setNetworkStatus(QString());  // 校验成功 → 网络恢复
                   });
  // 登录成功 → 刷新题目列表（旧链路行为等价迁移）
  QObject::connect(&webSessionManager, &alg::lc::LeetCodeSessionManager::loginSucceeded,
                   &problemService, &alg::ProblemService::refreshList);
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
                     window.errorBanner()->showError(MainWindow::tr("登录已过期，请重新登录"));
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
