#include "core/workspace_manager.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include "common/test_case.h"
#include "core/test_driver/test_driver_generator.h"
#include "infra/log_service.h"
#include "infra/sqlite_store.h"

namespace alg {

namespace {

constexpr const char* kProvider = "leetcode-cn";
constexpr const char* kMetadataName = "metadata.json";
constexpr int kTemplateVersion = 2;  // v2：驱动 main.cpp 增加 --case 单用例分支（TDD 6.4.2）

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
  // 审计 M10：统一 UTC 时间戳（此前 +08:00 硬编码在非东八区系统产生错误时间）
  return QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss.zzzZ"));
}

// 随包运行时头 → 工作区：缺失或内容落后于随包副本时覆盖刷新。
void refreshBundledHeader(const QString& dir, const QString& fileName) {
#ifndef ALGOIDE_SOURCE_DIR
#error "ALGOIDE_SOURCE_DIR 未定义（CMake 注入）"
#endif
  const QString target = dir + QLatin1Char('/') + fileName;
  const QString bundled =
      QString::fromUtf8(ALGOIDE_SOURCE_DIR) + QStringLiteral("/src/resources/") + fileName;
  if (!QFileInfo::exists(bundled)) {
    LOG_WARN("bundled {} not found: {}", fileName.toStdString(), bundled.toStdString());
    return;
  }
  if (QFileInfo::exists(target) && readFile(target) == readFile(bundled)) return;
  QFile::remove(target);
  if (QFile::copy(bundled, target)) {
    LOG_INFO("{} refreshed into workspace: {}", fileName.toStdString(), dir.toStdString());
  } else {
    LOG_WARN("{} refresh failed: {}", fileName.toStdString(), target.toStdString());
  }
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
    // 旧 metadata 无 questionId（提交接口需要）：用详情回填一次
    if (ws.questionId.isEmpty() && !detail.questionId.isEmpty()) {
      ws.questionId = detail.questionId;
      writeMetadata(ws);
    }
    // 审计 E-F6：打开即刷新 last_open_at（最近打开时间，此前有列无写）
    touchLastOpen(ws);
    writeSampleCase(ws, detail);
    prepareDriverFiles(dir, detail, &ws);
    return ws;
  }

  QDir().mkpath(dir + QStringLiteral("/tests"));
  QDir().mkpath(dir + QStringLiteral("/build"));
  ws = makeWorkspace(detail, dir);
  if (!QFileInfo::exists(solutionPath(ws)))
    writeTextFile(solutionPath(ws), cppStarterCode(detail).toUtf8());
  writeSampleCase(ws, detail);
  prepareDriverFiles(dir, detail, &ws);
  writeMetadata(ws);
  upsertRow(ws);
  LOG_INFO("workspace created: {}", dir.toStdString());
  return ws;
}

// 选题驱动文件（TDD 6.4.2）：
// - main.cpp 缺失或模板升级（且未被用户修改）时按签名确定性重生成；
// - lc_support.h / algoide_stl.h 为随包运行时头，按内容比对刷新（应用升级后
//   避免工作区残留旧副本导致编译失败）。
void WorkspaceManager::prepareDriverFiles(const QString& dir, const ProblemDetail& detail,
                                          Workspace* ws) const {
  if (!ws) return;

  refreshBundledHeader(dir, QStringLiteral("lc_support.h"));
  refreshBundledHeader(dir, QStringLiteral("algoide_stl.h"));

  const QString mainPath = dir + QStringLiteral("/main.cpp");
  const alg::test_driver::GeneratedDriver driver =
      alg::test_driver::TestDriverGenerator::generateFromMetadata(detail.metaData);
  const QByteArray generatedHash =
      QCryptographicHash::hash(driver.source.toUtf8(), QCryptographicHash::Sha1).toHex();

  // 生成时机：文件缺失；或模板版本升级且现有 main.cpp 与上次生成内容一致
  //（未被用户修改，TDD 6.4.2「模板升级后按快照确定性重新生成」）。
  bool regenerate = !QFileInfo::exists(mainPath);
  if (!regenerate && ws->templateVersion < kTemplateVersion) {
    if (ws->driverHash.isEmpty()) {
      regenerate = true;  // 旧版本未记录哈希 → 视为自动生成内容，升级一次
    } else {
      const QByteArray existingHash =
          QCryptographicHash::hash(readFile(mainPath), QCryptographicHash::Sha1).toHex();
      regenerate = (existingHash == ws->driverHash.toUtf8());
      if (!regenerate)
        LOG_INFO("main.cpp was edited by user, kept (template v{} -> v{})",
                 ws->templateVersion, kTemplateVersion);
    }
  }

  if (regenerate) {
    if (!writeTextFile(mainPath, driver.source.toUtf8())) {
      LOG_WARN("main.cpp write failed: {}", mainPath.toStdString());
      return;
    }
    ws->driverHash = QString::fromUtf8(generatedHash);
    ws->templateVersion = kTemplateVersion;
    if (!driver.mode.isEmpty()) ws->mode = driver.mode;
    writeMetadata(*ws);
    LOG_INFO("main.cpp generated (mode={}, template v{}): {}", driver.mode.toStdString(),
             kTemplateVersion, dir.toStdString());
    if (driver.mode == QStringLiteral("manual"))
      LOG_WARN("manual mode fallback: {}", driver.error.toStdString());
  }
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

QString WorkspaceManager::loadCustomInput(const Workspace& ws) const {
  if (!ws.isValid()) return {};
  return QString::fromUtf8(readFile(ws.path + QStringLiteral("/custom_input.txt")));
}

bool WorkspaceManager::saveCustomInput(const Workspace& ws, const QString& text) const {
  if (!ws.isValid()) return false;
  return writeTextFile(ws.path + QStringLiteral("/custom_input.txt"), text.toUtf8());
}

bool WorkspaceManager::writeMetadata(const Workspace& ws) const {
  if (!ws.isValid()) return false;
  const QJsonObject root{
      {"problemId", ws.problemId}, {"questionId", ws.questionId},
      {"title", ws.title},         {"titleSlug", ws.titleSlug},
      {"provider", ws.provider},   {"language", ws.language},
      {"templateVersion", ws.templateVersion},
      {"generatedAt", nowIso()},   {"mode", ws.mode},
      {"driverHash", ws.driverHash},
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
  ws.questionId = o.value("questionId").toString();
  ws.title = o.value("title").toString();
  ws.titleSlug = o.value("titleSlug").toString();
  ws.provider = o.value("provider").toString();
  ws.language = o.value("language").toString();
  ws.mode = o.value("mode").toString();
  ws.templateVersion = o.value("templateVersion").toInt(kTemplateVersion);
  ws.driverHash = o.value("driverHash").toString();
  ws.path = QDir::fromNativeSeparators(dir);
  return ws;
}

Workspace WorkspaceManager::makeWorkspace(const ProblemDetail& detail, const QString& dir) const {
  Workspace ws;
  ws.problemId = detail.frontendId;
  ws.questionId = detail.questionId;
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

int WorkspaceManager::workspaceDbId(const QString& problemId) const {
  if (!store_ || !store_->isOpen() || problemId.isEmpty()) return -1;
  QSqlQuery query(store_->database());
  query.prepare(QStringLiteral("SELECT id FROM workspace WHERE problem_id = ?"));
  query.addBindValue(problemId);
  if (!query.exec() || !query.next()) return -1;
  return query.value(0).toInt();
}

void WorkspaceManager::touchLastOpen(const Workspace& ws) const {
  if (!store_ || !store_->isOpen() || ws.problemId.isEmpty()) return;
  QSqlQuery query(store_->database());
  query.prepare(QStringLiteral("UPDATE workspace SET last_open_at = ? WHERE problem_id = ?"));
  query.addBindValue(nowIso());
  query.addBindValue(ws.problemId);
  if (!query.exec())
    LOG_WARN("workspace touch failed: {}", query.lastError().text().toStdString());
}

QString WorkspaceManager::metadataMode(const QString& titleSlug) const {
  if (titleSlug.isEmpty()) return QString();
  return fromMetadata(slugDir(titleSlug)).mode;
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
  QVector<ProblemExample> examples = detail.examples;
  if (examples.isEmpty() && !detail.sampleTestCase.isEmpty())
    examples.push_back({detail.sampleTestCase, QString()});
  if (examples.isEmpty()) return true;

  const QString dir = testsDir(ws);
  int idx = 0;
  for (const ProblemExample& ex : examples) {
    ++idx;
    const QString base = dir + QStringLiteral("/case_%1").arg(idx, 3, 10, QLatin1Char('0'));
    const QString inPath = base + QStringLiteral(".in");
    const QString disabledPath = inPath + QStringLiteral(".disabled");
    const QString outPath = base + QStringLiteral(".out");
    const QString metaPath = base + QStringLiteral(".meta.json");

    // 用户自定义用例（source=custom）不干预；示例用例尊重停用态（disabled 时不重建 .in）；
    // 已删除的示例用例（tombstone）不重建（审计：删除的示例用例重开不复活）。
    const QJsonObject meta =
        QJsonDocument::fromJson(readFile(metaPath)).object();
    if (!meta.isEmpty() &&
        (meta.value("source").toString() != QStringLiteral("sample") ||
         meta.value("deleted").toBool()))
      continue;

    // 期望输出为空时用解析结果回填（M3，AC-05）；停用用例也回填，启用后即可用。
    if (!QFileInfo::exists(outPath) || readFile(outPath).trimmed().isEmpty()) {
      QByteArray output = ex.output.toUtf8();
      if (!output.isEmpty() && !output.endsWith('\n')) output += '\n';
      if (!writeTextFile(outPath, output)) return false;
    }
    if (QFileInfo::exists(disabledPath)) continue;

    // .in 已存在不覆盖（用户可能改过输入）。
    if (!QFileInfo::exists(inPath)) {
      QByteArray input = ex.input.toUtf8();
      if (!input.endsWith('\n')) input += '\n';
      if (!writeTextFile(inPath, input)) return false;
    }
    if (!QFileInfo::exists(metaPath)) {
      const QJsonObject sampleMeta{
          {"source", "sample"},
          {"enabled", true},
      };
      writeTextFile(metaPath, QJsonDocument(sampleMeta).toJson(QJsonDocument::Indented));
    }
  }
  return true;
}

// --- 用例管理（PRD 8.5 / TDD 8.2：tests/ 文件为权威存储，test_case 表为 UI 索引） ---

QVector<TestCase> WorkspaceManager::loadCases(const Workspace& ws) const {
  // 注意：QDir 通配 case_*.in 会误匹配 case_NNN.in.disabled（* 可跨点号），
  // 因此用正则精确枚举 case_NNN 基名；meta.json 的 enabled 为权威，
  // 与文件扩展名矛盾时自修复（.in 与 .in.disabled 并存等）。
  QStringList bases;
  {
    const QDir dir(testsDir(ws));
    const QRegularExpression caseRe(QStringLiteral("^(case_\\d+)\\.in(?:\\.disabled)?$"));
    QDirIterator it(dir.path(), QDir::Files);
    while (it.hasNext()) {
      it.next();
      const QRegularExpressionMatch m = caseRe.match(it.fileName());
      if (m.hasMatch() && !bases.contains(m.captured(1))) bases << m.captured(1);
    }
    bases.sort();
  }

  QVector<TestCase> cases;
  cases.reserve(bases.size());
  const QString dir = testsDir(ws);
  for (const QString& base : bases) {
    const bool hasIn = QFileInfo::exists(dir + QStringLiteral("/") + base + QStringLiteral(".in"));
    const bool hasDisabled =
        QFileInfo::exists(dir + QStringLiteral("/") + base + QStringLiteral(".in.disabled"));

    TestCase c;
    c.file = base;
    c.enabled = hasIn;  // meta 缺失时以文件状态为准
    c.source = QStringLiteral("custom");
    const QJsonDocument meta =
        QJsonDocument::fromJson(readFile(dir + QStringLiteral("/") + base + QStringLiteral(".meta.json")));
    if (meta.isObject()) {
      c.enabled = meta.object().value("enabled").toBool(c.enabled);
      c.source = meta.object().value("source").toString(QStringLiteral("custom"));
    }
    // 自修复：meta enabled 为权威，删除矛盾文件
    if (c.enabled && hasDisabled) {
      QFile::remove(dir + QStringLiteral("/") + base + QStringLiteral(".in.disabled"));
      LOG_WARN("case file repaired: removed stale {}", (base + ".in.disabled").toStdString());
    }
    if (!c.enabled && hasIn) {
      QFile::remove(dir + QStringLiteral("/") + base + QStringLiteral(".in"));
      LOG_WARN("case file repaired: removed stale {}", (base + ".in").toStdString());
    }
    const QString activeName = c.enabled ? base + QStringLiteral(".in")
                                         : base + QStringLiteral(".in.disabled");
    c.input = QString::fromUtf8(readFile(dir + QStringLiteral("/") + activeName));
    c.expectedOutput =
        QString::fromUtf8(readFile(dir + QStringLiteral("/") + base + QStringLiteral(".out")));
    syncCaseRow(ws, c);  // 表索引修复（以文件为准）
    cases.push_back(std::move(c));
  }
  return cases;
}

QString WorkspaceManager::nextCaseFile(const Workspace& ws) const {
  int maxN = 0;
  const QDir dir(testsDir(ws));
  const QStringList names =
      dir.entryList({QStringLiteral("case_*.in"), QStringLiteral("case_*.in.disabled")},
                    QDir::Files);
  const QRegularExpression re(QStringLiteral("^case_(\\d+)"));
  for (const QString& name : names) {
    const QRegularExpressionMatch m = re.match(name);
    if (m.hasMatch()) maxN = qMax(maxN, m.captured(1).toInt());
  }
  return QStringLiteral("case_%1").arg(maxN + 1, 3, 10, QLatin1Char('0'));
}

bool WorkspaceManager::saveCase(const Workspace& ws, const TestCase& c) {
  if (c.file.isEmpty()) return false;
  const QString dir = testsDir(ws);
  QByteArray input = c.input.toUtf8();
  if (!input.endsWith('\n')) input += '\n';
  QByteArray output = c.expectedOutput.toUtf8();
  if (!output.isEmpty() && !output.endsWith('\n')) output += '\n';
  if (!writeTextFile(dir + QStringLiteral("/") + c.file + QStringLiteral(".in"), input))
    return false;
  if (!writeTextFile(dir + QStringLiteral("/") + c.file + QStringLiteral(".out"), output))
    return false;
  const QJsonObject meta{
      {"source", c.source.isEmpty() ? QStringLiteral("custom") : c.source},
      {"enabled", c.enabled},
  };
  writeTextFile(dir + QStringLiteral("/") + c.file + QStringLiteral(".meta.json"),
                QJsonDocument(meta).toJson(QJsonDocument::Indented));
  // 启停状态与扩展名对齐：禁用 → case_NNN.in.disabled（驱动批量扫描只认 *.in）
  const QString inPath = dir + QStringLiteral("/") + c.file + QStringLiteral(".in");
  if (c.enabled) {
    QFile::remove(inPath + QStringLiteral(".disabled"));
  } else {
    QFile::rename(inPath, inPath + QStringLiteral(".disabled"));
  }
  syncCaseRow(ws, c);
  return true;
}

bool WorkspaceManager::deleteCase(const Workspace& ws, const QString& file) {
  if (file.isEmpty()) return false;
  const QString dir = testsDir(ws);
  // 示例用例删除 → 写 tombstone（meta.json 保留 deleted:true），重开题目不复活；
  // 自定义用例删除 → 全部清理。
  const QString metaPath = dir + QStringLiteral("/") + file + QStringLiteral(".meta.json");
  const QJsonObject meta = QJsonDocument::fromJson(readFile(metaPath)).object();
  const bool wasSample = meta.value("source").toString() == QStringLiteral("sample");
  QFile::remove(dir + QStringLiteral("/") + file + QStringLiteral(".in"));
  QFile::remove(dir + QStringLiteral("/") + file + QStringLiteral(".in.disabled"));
  QFile::remove(dir + QStringLiteral("/") + file + QStringLiteral(".out"));
  if (wasSample) {
    QJsonObject tomb{{"source", QStringLiteral("sample")},
                     {"enabled", false},
                     {"deleted", true}};
    writeTextFile(metaPath, QJsonDocument(tomb).toJson(QJsonDocument::Indented));
  } else {
    QFile::remove(metaPath);
  }
  deleteCaseRow(ws, file);
  return true;
}

bool WorkspaceManager::setCaseEnabled(const Workspace& ws, const QString& file, bool enabled) {
  const QString dir = testsDir(ws);
  const QString inPath = dir + QStringLiteral("/") + file + QStringLiteral(".in");
  const QString disabledPath = inPath + QStringLiteral(".disabled");
  if (enabled && !QFileInfo::exists(inPath) && QFileInfo::exists(disabledPath)) {
    if (!QFile::rename(disabledPath, inPath)) return false;
  } else if (!enabled && QFileInfo::exists(inPath)) {
    if (!QFile::rename(inPath, disabledPath)) return false;
  }

  const QString metaPath = dir + QStringLiteral("/") + file + QStringLiteral(".meta.json");
  QJsonObject meta = QJsonDocument::fromJson(readFile(metaPath)).object();
  if (meta.isEmpty()) meta = QJsonObject{{"source", QStringLiteral("custom")}};
  meta.insert(QStringLiteral("enabled"), enabled);
  writeTextFile(metaPath, QJsonDocument(meta).toJson(QJsonDocument::Indented));

  TestCase c;
  c.file = file;
  c.input = QString::fromUtf8(readFile(enabled ? inPath : disabledPath));
  c.expectedOutput = QString::fromUtf8(readFile(dir + QStringLiteral("/") + file + QStringLiteral(".out")));
  c.enabled = enabled;
  c.source = meta.value("source").toString(QStringLiteral("custom"));
  syncCaseRow(ws, c);
  return true;
}

void WorkspaceManager::syncCaseRow(const Workspace& ws, const TestCase& c) const {
  if (!store_ || !store_->isOpen()) return;
  const int wsId = workspaceDbId(ws.problemId);
  if (wsId < 0) return;
  QSqlQuery query(store_->database());
  query.prepare(
      QStringLiteral("INSERT INTO test_case(workspace_id, file_name, input, expected_output,"
                     " source, enabled) VALUES(?, ?, ?, ?, ?, ?)"
                     " ON CONFLICT(workspace_id, file_name) DO UPDATE SET"
                     " input = excluded.input, expected_output = excluded.expected_output,"
                     " source = excluded.source, enabled = excluded.enabled"));
  query.addBindValue(wsId);
  query.addBindValue(c.file);
  query.addBindValue(c.input);
  query.addBindValue(c.expectedOutput);
  query.addBindValue(c.source);
  query.addBindValue(c.enabled ? 1 : 0);
  if (!query.exec())
    LOG_WARN("test_case upsert failed: {}", query.lastError().text().toStdString());
}

void WorkspaceManager::deleteCaseRow(const Workspace& ws, const QString& file) const {
  if (!store_ || !store_->isOpen()) return;
  const int wsId = workspaceDbId(ws.problemId);
  if (wsId < 0) return;
  QSqlQuery query(store_->database());
  query.prepare(QStringLiteral("DELETE FROM test_case WHERE workspace_id = ? AND file_name = ?"));
  query.addBindValue(wsId);
  query.addBindValue(file);
  if (!query.exec())
    LOG_WARN("test_case delete failed: {}", query.lastError().text().toStdString());
}

}  // namespace alg
