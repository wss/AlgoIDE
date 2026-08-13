#include "core/workspace_manager.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include "infra/log_service.h"
#include "infra/sqlite_store.h"

namespace alg {

namespace {

constexpr const char* kProvider = "leetcode-cn";
constexpr const char* kMetadataName = "metadata.json";
constexpr int kTemplateVersion = 1;

bool writeTextFile(const QString& path, const QByteArray& data) {
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
  return file.write(data) == data.size();
}

QByteArray readFile(const QString& path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return {};
  return file.readAll();
}

QString nowIso() {
  return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss.zzz+08:00"));
}

}  // namespace

WorkspaceManager::WorkspaceManager(SqliteStore* store, QString workspaceRoot)
    : store_(store), workspaceRoot_(QDir::fromNativeSeparators(workspaceRoot)) {}

QString WorkspaceManager::slugDir(const QString& titleSlug) const {
  return workspaceRoot_ + QStringLiteral("/") + QString::fromUtf8(kProvider) + QStringLiteral("/") +
         titleSlug;
}

bool WorkspaceManager::exists(const QString& titleSlug) const {
  return QDir(slugDir(titleSlug)).exists();
}

Workspace WorkspaceManager::createWorkspace(const ProblemDetail& detail) {
  Workspace ws;
  if (!detail.isValid()) return ws;
  const QString dir = slugDir(detail.titleSlug);

  if (QDir(dir).exists()) {
    // 复用已有工作区：不覆盖用户代码/用例，仅补齐元数据。
    ws = fromMetadata(dir);
    if (ws.titleSlug.isEmpty()) {
      ws = makeWorkspace(detail, dir);
      writeMetadata(ws);
      upsertRow(ws);
    }
    // 历史 bug：列表缓存被误当成详情时会写成空模板；有真实 snippet 时补写一次。
    const QString sol = solutionPath(ws);
    const QByteArray existing = readFile(sol).trimmed();
    const QString starter = cppStarterCode(detail);
    const QByteArray placeholder = QByteArrayLiteral("class Solution {};");
    if ((existing.isEmpty() || existing == placeholder) &&
        starter.trimmed().toUtf8() != placeholder) {
      writeTextFile(sol, starter.toUtf8());
    }
    writeSampleCase(ws, detail);
    return ws;
  }

  QDir().mkpath(dir + QStringLiteral("/tests"));
  QDir().mkpath(dir + QStringLiteral("/build"));
  ws = makeWorkspace(detail, dir);
  if (!QFileInfo::exists(solutionPath(ws)))
    writeTextFile(solutionPath(ws), cppStarterCode(detail).toUtf8());
  writeSampleCase(ws, detail);
  writeMetadata(ws);
  upsertRow(ws);
  LOG_INFO("workspace created: {}", dir.toStdString());
  return ws;
}

bool WorkspaceManager::openWorkspace(const QString& titleSlug, Workspace* out) const {
  if (!out || titleSlug.isEmpty()) return false;
  QString dir;
  if (store_ && store_->isOpen()) {
    QSqlQuery idQuery(store_->database());
    idQuery.prepare(QStringLiteral("SELECT id FROM problem_cache WHERE title_slug = ?"));
    idQuery.addBindValue(titleSlug);
    if (idQuery.exec() && idQuery.next()) {
      QSqlQuery wsQuery(store_->database());
      wsQuery.prepare(QStringLiteral("SELECT path FROM workspace WHERE problem_id = ?"));
      wsQuery.addBindValue(idQuery.value(0).toString());
      if (wsQuery.exec() && wsQuery.next()) dir = wsQuery.value(0).toString();
    }
  }
  if (dir.isEmpty()) dir = slugDir(titleSlug);
  *out = fromMetadata(dir);
  return out->isValid();
}

QString WorkspaceManager::solutionPath(const Workspace& ws) const {
  return ws.path + QStringLiteral("/solution.cpp");
}

QString WorkspaceManager::testsDir(const Workspace& ws) const {
  return ws.path + QStringLiteral("/tests");
}

QString WorkspaceManager::buildDir(const Workspace& ws) const {
  return ws.path + QStringLiteral("/build");
}

bool WorkspaceManager::writeMetadata(const Workspace& ws) const {
  if (!ws.isValid()) return false;
  const QJsonObject root{
      {"problemId", ws.problemId}, {"title", ws.title},
      {"titleSlug", ws.titleSlug}, {"provider", ws.provider},
      {"language", ws.language},   {"templateVersion", ws.templateVersion},
      {"generatedAt", nowIso()},   {"mode", ws.mode},
  };
  return writeTextFile(ws.path + QStringLiteral("/") + kMetadataName,
                       QJsonDocument(root).toJson(QJsonDocument::Indented));
}

Workspace WorkspaceManager::fromMetadata(const QString& dir) const {
  Workspace ws;
  const QJsonDocument doc =
      QJsonDocument::fromJson(readFile(dir + QStringLiteral("/") + kMetadataName));
  if (!doc.isObject()) return ws;
  const QJsonObject o = doc.object();
  ws.problemId = o.value("problemId").toString();
  ws.title = o.value("title").toString();
  ws.titleSlug = o.value("titleSlug").toString();
  ws.provider = o.value("provider").toString();
  ws.language = o.value("language").toString();
  ws.mode = o.value("mode").toString();
  ws.templateVersion = o.value("templateVersion").toInt(kTemplateVersion);
  ws.path = QDir::fromNativeSeparators(dir);
  return ws;
}

Workspace WorkspaceManager::makeWorkspace(const ProblemDetail& detail, const QString& dir) const {
  Workspace ws;
  ws.problemId = detail.frontendId;
  ws.title = detail.title;
  ws.titleSlug = detail.titleSlug;
  ws.provider = QString::fromUtf8(kProvider);
  ws.language = QStringLiteral("cpp");
  ws.mode = QStringLiteral("auto");
  ws.templateVersion = kTemplateVersion;
  ws.path = QDir::fromNativeSeparators(dir);
  return ws;
}

bool WorkspaceManager::upsertRow(const Workspace& ws) const {
  if (!store_ || !store_->isOpen()) return false;
  QSqlQuery query(store_->database());
  query.prepare(
      QStringLiteral("INSERT INTO workspace(problem_id, path, status, created_at, updated_at,"
                     " last_open_at) VALUES(?, ?, 'open', ?, ?, ?)"
                     " ON CONFLICT(problem_id) DO UPDATE SET"
                     " path = excluded.path, updated_at = excluded.updated_at,"
                     " last_open_at = excluded.last_open_at"));
  const QString now = nowIso();
  query.addBindValue(ws.problemId);
  query.addBindValue(ws.path);
  query.addBindValue(now);
  query.addBindValue(now);
  query.addBindValue(now);
  if (!query.exec()) {
    LOG_WARN("workspace upsert failed: {}", query.lastError().text().toStdString());
    return false;
  }
  return true;
}

QString WorkspaceManager::cppStarterCode(const ProblemDetail& detail) {
  for (const CodeSnippet& snippet : detail.codeSnippets) {
    if (snippet.langSlug == QStringLiteral("cpp") || snippet.lang == QStringLiteral("C++")) {
      return snippet.code.isEmpty() ? QStringLiteral("class Solution {};\n") : snippet.code;
    }
  }
  return QStringLiteral("class Solution {};\n");
}

bool WorkspaceManager::writeSampleCase(const Workspace& ws, const ProblemDetail& detail) const {
  if (detail.sampleTestCase.isEmpty()) return true;
  const QString dir = testsDir(ws);
  const QString inPath = dir + QStringLiteral("/case_001.in");
  if (QFileInfo::exists(inPath)) return true;

  QByteArray sample = detail.sampleTestCase.toUtf8();
  if (!sample.endsWith('\n')) sample += '\n';
  if (!writeTextFile(inPath, sample)) return false;

  const QJsonObject meta{
      {"source", "sample"},
      {"enabled", true},
  };
  writeTextFile(dir + QStringLiteral("/case_001.meta.json"),
                QJsonDocument(meta).toJson(QJsonDocument::Indented));
  writeTextFile(dir + QStringLiteral("/case_001.out"), QByteArray());
  return true;
}

}  // namespace alg
