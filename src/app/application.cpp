#include "app/application.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFutureWatcher>

#include "common/error_codes.h"
#include "common/session.h"
#include "core/problem_cache.h"
#include "core/problem_service.h"
#include "core/session_import.h"
#include "core/session_manager.h"
#include "infra/callback_server.h"
#include "infra/log_service.h"
#include "infra/network_client.h"
#include "infra/secure_storage.h"
#include "infra/sqlite_store.h"
#include "providers/leetcode/leetcode_api_spec.h"
#include "providers/leetcode/leetcode_provider.h"
#include "ui/error_banner.h"
#include "ui/main_window.h"
#include "ui/problem_detail_panel.h"
#include "ui/problems_panel.h"
#include "ui/session_dialog.h"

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

  MainWindow window;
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

  // 登录链路（TDD 6.1 / 6.12.3）
  // 任一请求 401/403 → 会话失效：清本地登录态并弹窗重新登录。
  QObject::connect(&networkClient, &alg::NetworkClient::sessionExpiredDetected, &sessionManager,
                   &alg::SessionManager::markSessionExpired);
  QObject::connect(&window, &MainWindow::loginRequested, window.sessionDialog(), &QDialog::open);
  QObject::connect(&window, &MainWindow::logoutRequested, &sessionManager,
                   [&window, &sessionManager]() {
                     sessionManager.clearSession();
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
