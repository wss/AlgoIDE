#include "infra/sqlite_store.h"

#include <QDir>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

#include "infra/log_service.h"

namespace alg {

namespace {

// TDD 8.2 SQLite Schema；problem_cache 在基线之上增补两个列，
// 用于离线完整展示题目（中文描述 / 代码模板），见 TDD 修订记录。
const char* kSchemaStatements[] = {
    "CREATE TABLE IF NOT EXISTS settings ("
    " key   TEXT PRIMARY KEY,"
    " value TEXT NOT NULL)",

    "CREATE TABLE IF NOT EXISTS session ("
    " provider_id    TEXT PRIMARY KEY,"
    " encrypted_data BLOB NOT NULL,"
    " expires_at     TEXT,"
    " created_at     TEXT NOT NULL)",

    "CREATE TABLE IF NOT EXISTS problem_cache ("
    " id                    TEXT PRIMARY KEY,"
    " title                 TEXT NOT NULL,"
    " title_slug            TEXT NOT NULL,"
    " difficulty            TEXT,"
    " tags_json             TEXT,"
    " description           TEXT,"
    " translated_content    TEXT,"
    " starter_code          TEXT,"
    " code_snippets_json    TEXT,"
    " meta_json             TEXT,"
    " examples_json         TEXT,"
    " fetched_at            TEXT NOT NULL)",

    "CREATE TABLE IF NOT EXISTS workspace ("
    " id          INTEGER PRIMARY KEY AUTOINCREMENT,"
    " problem_id  TEXT NOT NULL UNIQUE,"
    " path        TEXT NOT NULL,"
    " status      TEXT NOT NULL DEFAULT 'open',"
    " created_at  TEXT NOT NULL,"
    " updated_at  TEXT NOT NULL,"
    " last_open_at TEXT)",

    "CREATE TABLE IF NOT EXISTS test_case ("
    " id              INTEGER PRIMARY KEY AUTOINCREMENT,"
    " workspace_id    INTEGER NOT NULL,"
    " file_name       TEXT NOT NULL DEFAULT '',"
    " input           TEXT NOT NULL,"
    " expected_output TEXT NOT NULL,"
    " source          TEXT NOT NULL DEFAULT 'custom',"
    " enabled         INTEGER NOT NULL DEFAULT 1)",

    "CREATE TABLE IF NOT EXISTS submission ("
    " id           INTEGER PRIMARY KEY AUTOINCREMENT,"
    " workspace_id INTEGER NOT NULL,"
    " problem_id   TEXT NOT NULL,"
    " source_code  TEXT NOT NULL,"
    " status       TEXT NOT NULL,"
    " detail       TEXT,"
    " submitted_at TEXT NOT NULL,"
    " judged_at    TEXT)",
};

}  // namespace

SqliteStore::~SqliteStore() {
  if (open_ && !connectionName_.isEmpty()) {
    QSqlDatabase db = QSqlDatabase::database(connectionName_, false);
    if (db.isOpen()) db.close();
    QSqlDatabase::removeDatabase(connectionName_);
  }
}

QString SqliteStore::defaultPath() {
  const QString appData = qEnvironmentVariable("APPDATA");
  if (!appData.isEmpty()) return QDir(appData).filePath(QStringLiteral("AlgoIDE/algoide.db"));
  return QDir::home().filePath(QStringLiteral(".algoide/algoide.db"));
}

bool SqliteStore::open(const QString& path) {
  if (open_) return true;
  path_ = path;
  connectionName_ = QStringLiteral("algoide_") + QUuid::createUuid().toString(QUuid::WithoutBraces);

  const auto closeAndForget = [this]() {
    if (!connectionName_.isEmpty()) {
      QSqlDatabase db = QSqlDatabase::database(connectionName_, false);
      if (db.isOpen()) db.close();
      QSqlDatabase::removeDatabase(connectionName_);
      connectionName_.clear();
    }
  };

  QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName_);
  db.setDatabaseName(path);
  if (!db.open()) {
    LOG_ERROR("sqlite open failed: {}", db.lastError().text().toStdString());
    closeAndForget();
    return false;
  }
  open_ = true;
  if (!migrate()) {
    closeAndForget();
    open_ = false;
    return false;
  }
  LOG_INFO("sqlite store opened: {}", path.toStdString());
  return true;
}

QSqlDatabase SqliteStore::database() const {
  return QSqlDatabase::database(connectionName_, false);
}

bool SqliteStore::exec(const QString& sql) {
  QSqlQuery query(database());
  if (!query.exec(sql)) {
    LOG_ERROR("sqlite exec failed: {}", query.lastError().text().toStdString());
    return false;
  }
  return true;
}

bool SqliteStore::migrate() {
  if (!exec(QStringLiteral("PRAGMA foreign_keys = ON"))) return false;
  for (const char* statement : kSchemaStatements) {
    if (!exec(QString::fromUtf8(statement))) return false;
  }
  // M3 迁移：test_case 增加 file_name 列（tests/ 文件为权威存储，表为 UI 索引）。
  // 旧库无此列 → ALTER 补列；新库建表已含该列，报 duplicate column 视为已迁移。
  QSqlQuery query(database());
  if (!query.exec(QStringLiteral("ALTER TABLE test_case ADD COLUMN file_name TEXT NOT NULL DEFAULT ''"))) {
    const QString error = query.lastError().text();
    if (error.contains(QStringLiteral("duplicate column"), Qt::CaseInsensitive)) {
      // 已迁移
    } else {
      LOG_ERROR("sqlite migrate failed (test_case.file_name): {}", error.toStdString());
      return false;
    }
  }
  // test_case 行唯一键：workspace_id + file_name（saveCase 的 upsert 冲突目标）
  if (!exec(QStringLiteral(
          "CREATE UNIQUE INDEX IF NOT EXISTS idx_test_case_ws_file"
          " ON test_case(workspace_id, file_name)")))
    return false;
  return true;
}

}  // namespace alg
