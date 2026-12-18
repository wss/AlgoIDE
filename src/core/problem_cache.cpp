#include "core/problem_cache.h"

#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include "infra/log_service.h"
#include "infra/sqlite_store.h"

namespace alg {

namespace {

// v2 = 全量分页拉取时代（V1.7）：旧键残留的"100 题缓存"不再视为新鲜，
// 升级后首次启动会强制重拉全量（PRD 8.1 V1.4）。
constexpr const char* kListFetchedAtKey = "problem_list_fetched_at_v2";
constexpr const char* kIsoFormat = "yyyy-MM-ddTHH:mm:ss.zzzZ";

QString nowIso() {
  return QDateTime::currentDateTimeUtc().toString(kIsoFormat);
}

bool parseIso(const QString& text, QDateTime* out) {
  const QDateTime dt = QDateTime::fromString(text, kIsoFormat);
  if (!dt.isValid()) return false;
  *out = dt;
  return true;
}

QString settingValue(SqliteStore* store, const QString& key) {
  if (!store || !store->isOpen()) return {};
  QSqlQuery query(store->database());
  query.prepare(QStringLiteral("SELECT value FROM settings WHERE key = ?"));
  query.addBindValue(key);
  if (!query.exec() || !query.next()) return {};
  return query.value(0).toString();
}

bool setSettingValue(SqliteStore* store, const QString& key, const QString& value) {
  if (!store || !store->isOpen()) return false;
  QSqlQuery query(store->database());
  query.prepare(
      QStringLiteral("INSERT INTO settings(key, value) VALUES(?, ?) "
                     "ON CONFLICT(key) DO UPDATE SET value = excluded.value"));
  query.addBindValue(key);
  query.addBindValue(value);
  return query.exec();
}

}  // namespace

ProblemCache::ProblemCache(SqliteStore* store) : store_(store) {}

QVector<Problem> ProblemCache::list() const {
  QVector<Problem> out;
  if (!store_ || !store_->isOpen()) return out;
  QSqlQuery query(store_->database());
  // M9：离线排序与在线 problemIdLess 一致——纯数字题号升序在前，LCP/剑指等非数字题号殿后。
  if (!query.exec(QStringLiteral(
          "SELECT id, title, title_cn, title_slug, difficulty, tags_json, status, paid_only "
          "FROM problem_cache "
          "ORDER BY (id GLOB '[0-9]*') DESC, CAST(id AS INTEGER) ASC, id ASC"))) {
    LOG_WARN("problem_cache list query failed: {}", query.lastError().text().toStdString());
    return out;
  }
  while (query.next()) {
    Problem p;
    p.frontendId = query.value(0).toString();
    p.title = query.value(1).toString();
    p.titleCn = query.value(2).toString();
    p.titleSlug = query.value(3).toString();
    p.difficulty = query.value(4).toString();
    p.tags = tagsFromJson(query.value(5).toByteArray());
    p.status = query.value(6).toString();  // 做题状态（列表右侧 ✅ 标记）
    p.paidOnly = query.value(7).toBool();
    out.push_back(std::move(p));
  }
  return out;
}

bool ProblemCache::putList(const QVector<Problem>& problems) {
  if (!store_ || !store_->isOpen()) return false;
  if (problems.isEmpty()) return true;

  // 批量写入（~4400 行）开启事务，避免 UI 线程卡顿（~10000 次 stmt）。
  if (!store_->database().transaction()) return false;

  QSqlQuery query(store_->database());
  query.prepare(
      QStringLiteral("INSERT INTO problem_cache"
                     " (id, title, title_cn, title_slug, difficulty, tags_json, status, paid_only,"
                     "  fetched_at) VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?)"
                     " ON CONFLICT(id) DO UPDATE SET"
                     " title = excluded.title,"
                     " title_cn = excluded.title_cn,"
                     " title_slug = excluded.title_slug,"
                     " difficulty = excluded.difficulty,"
                     " tags_json = excluded.tags_json,"
                     " status = excluded.status,"
                     " paid_only = excluded.paid_only,"
                     " fetched_at = excluded.fetched_at"));

  const QString now = nowIso();
  for (const Problem& p : problems) {
    if (!p.isValid()) continue;
    query.addBindValue(p.frontendId);
    query.addBindValue(p.title);
    query.addBindValue(p.titleCn);
    query.addBindValue(p.titleSlug);
    query.addBindValue(p.difficulty);
    query.addBindValue(QString::fromUtf8(tagsToJson(p.tags)));
    query.addBindValue(p.status);  // 做题状态（列表右侧 ✅ 标记）
    query.addBindValue(p.paidOnly ? 1 : 0);
    query.addBindValue(now);
    if (!query.exec()) {
      LOG_WARN("problem_cache upsert failed: {}", query.lastError().text().toStdString());
      store_->database().rollback();
      return false;
    }
  }
  if (!store_->database().commit()) return false;
  return setSettingValue(store_, QString::fromUtf8(kListFetchedAtKey), now);
}

int ProblemCache::problemCount() const {
  if (!store_ || !store_->isOpen()) return 0;
  QSqlQuery query(store_->database());
  if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM problem_cache"))) return 0;
  return query.next() ? query.value(0).toInt() : 0;
}

QSet<QString> ProblemCache::titleSlugs() const {
  QSet<QString> out;
  if (!store_ || !store_->isOpen()) return out;
  QSqlQuery query(store_->database());
  if (!query.exec(QStringLiteral("SELECT title_slug FROM problem_cache"))) return out;
  while (query.next()) {
    const QString slug = query.value(0).toString();
    if (!slug.isEmpty()) out.insert(slug);
  }
  return out;
}

bool ProblemCache::hasAnyStatus() const {
  if (!store_ || !store_->isOpen()) return false;
  QSqlQuery query(store_->database());
  if (!query.exec(
          QStringLiteral("SELECT COUNT(*) FROM problem_cache WHERE status IN ('AC','TRIED')")))
    return false;
  return query.next() && query.value(0).toInt() > 0;
}

int ProblemCache::updateStatuses(const QVector<ProblemStatusItem>& items) {
  if (!store_ || !store_->isOpen() || items.isEmpty()) return 0;

  // 状态快照通常与缓存完全一致。先比较再写，避免 4500+ 次无效 UPDATE
  // 及由此引发的整表重读；COALESCE 让 SQL NULL 与空状态视为同值。
  QHash<QString, QString> currentStatuses;
  QSqlQuery query(store_->database());
  if (!query.exec(QStringLiteral("SELECT id, COALESCE(status, '') FROM problem_cache"))) {
    LOG_WARN("problem_cache status query failed: {}", query.lastError().text().toStdString());
    return 0;
  }
  while (query.next()) currentStatuses.insert(query.value(0).toString(), query.value(1).toString());

  QHash<QString, QString> pendingUpdates;
  for (const ProblemStatusItem& item : items) {
    if (item.frontendId.isEmpty()) continue;
    const auto current = currentStatuses.find(item.frontendId);
    if (current == currentStatuses.end() || current.value() == item.status) continue;
    current.value() = item.status;
    pendingUpdates.insert(item.frontendId, item.status);
  }
  if (pendingUpdates.isEmpty()) return 0;

  // 仅真实变化进入事务；同一题号在快照中重复出现时只写最终状态。
  if (!store_->database().transaction()) return 0;
  query.prepare(QStringLiteral("UPDATE problem_cache SET status = ? WHERE id = ?"));
  int updated = 0;
  for (auto it = pendingUpdates.cbegin(); it != pendingUpdates.cend(); ++it) {
    query.addBindValue(it.value());
    query.addBindValue(it.key());
    if (!query.exec()) {
      LOG_WARN("problem_cache status update failed: {}", query.lastError().text().toStdString());
      store_->database().rollback();
      return 0;
    }
    updated += query.numRowsAffected() > 0 ? 1 : 0;
  }
  if (!store_->database().commit()) {
    LOG_WARN("problem_cache status transaction commit failed");
    return 0;
  }
  return updated;
}

ProblemDetail ProblemCache::detail(const QString& titleSlug) const {
  ProblemDetail d;
  if (titleSlug.isEmpty() || !store_ || !store_->isOpen()) return d;

  QSqlQuery query(store_->database());
  query.prepare(
      QStringLiteral("SELECT id, title, title_cn, title_slug, difficulty, description,"
                     " translated_content, meta_json, examples_json, tags_json,"
                     " code_snippets_json, question_id, status, paid_only"
                     " FROM problem_cache WHERE title_slug = ?"));
  query.addBindValue(titleSlug);
  if (!query.exec()) {
    LOG_WARN("problem_cache detail query failed: {}", query.lastError().text().toStdString());
    return d;
  }
  if (!query.next()) return d;
  // RC-2：即使旧版本曾缓存会员题面，也绝不向社区版 UI 返回。
  if (query.value(13).toBool()) return {};

  d.frontendId = query.value(0).toString();
  d.title = query.value(1).toString();
  d.translatedTitle = query.value(2).toString();  // title_cn 列（详情面板中文标题）
  d.titleSlug = query.value(3).toString();
  d.difficulty = query.value(4).toString();
  d.content = query.value(5).toString();
  d.translatedContent = query.value(6).toString();
  d.metaData = query.value(7).toString();
  d.examples = examplesFromJson(query.value(8).toString());
  d.sampleTestCase = examplesToSample(query.value(8).toString());
  d.tags = tagsFromJson(query.value(9).toByteArray());
  d.codeSnippets = snippetsFromJson(query.value(10).toByteArray());

  // 列表 putList 只会写入 id/title/slug 等摘要字段；无题面/模板时不算详情。
  // 否则 openProblem 会把列表行当成「新鲜详情」而跳过 GraphQL 拉取。
  if (d.content.isEmpty() && d.translatedContent.isEmpty() && d.codeSnippets.isEmpty()) return {};

  // M1：真实 questionId 仅在 putDetail 时写入；非空优先，否则回退 frontendId（历史行兼容）。
  const QString questionId = query.value(11).toString();
  d.questionId = questionId.isEmpty() ? d.frontendId : questionId;
  // 详情行 status 回填（列表行写入后可见；详情行若无 status 则为空）。
  d.status = query.value(12).toString();
  return d;
}

QString ProblemCache::dbPath() const {
  return store_ ? store_->path() : QString();
}

bool ProblemCache::hasDetail(const QString& titleSlug) const {
  return detail(titleSlug).isValid();
}

bool ProblemCache::isPaidOnly(const QString& titleSlug) const {
  if (titleSlug.isEmpty() || !store_ || !store_->isOpen()) return false;
  QSqlQuery query(store_->database());
  query.prepare(QStringLiteral("SELECT paid_only FROM problem_cache WHERE title_slug = ?"));
  query.addBindValue(titleSlug);
  return query.exec() && query.next() && query.value(0).toBool();
}

bool ProblemCache::setPaidOnly(const QString& titleSlug, bool paidOnly) {
  if (titleSlug.isEmpty() || !store_ || !store_->isOpen()) return false;
  QSqlQuery query(store_->database());
  query.prepare(QStringLiteral("UPDATE problem_cache SET paid_only = ? WHERE title_slug = ?"));
  query.addBindValue(paidOnly ? 1 : 0);
  query.addBindValue(titleSlug);
  return query.exec();
}

bool ProblemCache::putDetail(const ProblemDetail& detail) {
  if (!detail.isValid() || !store_ || !store_->isOpen() || detail.paidOnly) return false;

  QSqlQuery query(store_->database());
  query.prepare(
      QStringLiteral("INSERT INTO problem_cache"
                     " (id, title, title_cn, title_slug, difficulty, tags_json, description,"
                     "  translated_content, starter_code, code_snippets_json, meta_json,"
                     "  question_id, examples_json, paid_only, fetched_at)"
                     " VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"
                     " ON CONFLICT(id) DO UPDATE SET"
                     " title = excluded.title,"
                     " title_cn = excluded.title_cn,"
                     " title_slug = excluded.title_slug,"
                     " difficulty = excluded.difficulty,"
                     " tags_json = excluded.tags_json,"
                     " description = excluded.description,"
                     " translated_content = excluded.translated_content,"
                     " starter_code = excluded.starter_code,"
                     " code_snippets_json = excluded.code_snippets_json,"
                     " meta_json = excluded.meta_json,"
                     " question_id = excluded.question_id,"
                     " examples_json = excluded.examples_json,"
                     " paid_only = excluded.paid_only,"
                     " fetched_at = excluded.fetched_at"));

  query.addBindValue(detail.frontendId);
  query.addBindValue(detail.title);
  // 列表行来自 problemsetQuestionList（titleCn 字段）；详情行用 translatedTitle 兜底回填
  query.addBindValue(detail.translatedTitle);
  query.addBindValue(detail.titleSlug);
  query.addBindValue(detail.difficulty);
  query.addBindValue(QString::fromUtf8(tagsToJson(detail.tags)));
  query.addBindValue(detail.content);
  query.addBindValue(detail.translatedContent);
  query.addBindValue(QString());  // starter_code：M1 未生成工作区模板
  query.addBindValue(QString::fromUtf8(snippetsToJson(detail.codeSnippets)));
  query.addBindValue(detail.metaData);
  // M1：真实 questionId（提交接口需要），与 frontendId 分离落库。
  query.addBindValue(detail.questionId);
  {
    // 兜底：调用方未填充 examples 时以 sampleTestCase 作为单组示例输入存储
    QVector<ProblemExample> examples = detail.examples;
    if (examples.isEmpty() && !detail.sampleTestCase.isEmpty())
      examples.push_back({detail.sampleTestCase, QString()});
    query.addBindValue(examplesToJson(examples));
  }
  query.addBindValue(0);  // paidOnly=true 的详情在入口即拒绝，不写入社区版缓存
  query.addBindValue(nowIso());
  if (!query.exec()) {
    LOG_WARN("problem_cache detail upsert failed: {}", query.lastError().text().toStdString());
    return false;
  }
  return true;
}

void ProblemCache::setListFreshnessMinutes(int minutes) {
  listFreshnessMinutes_ = qMax(0, minutes);
}

bool ProblemCache::isListFresh() const {
  if (!store_ || !store_->isOpen()) return false;
  const QString value = settingValue(store_, QString::fromUtf8(kListFetchedAtKey));
  QDateTime fetched;
  if (!parseIso(value, &fetched)) return false;
  if (list().isEmpty()) return false;
  // A-F10：按可配置的新鲜度间隔（分钟）判断。
  return fetched.secsTo(QDateTime::currentDateTimeUtc()) < listFreshnessMinutes_ * 60;
}

bool ProblemCache::isDetailFresh(const QString& titleSlug, int maxAgeHours) const {
  if (titleSlug.isEmpty() || !store_ || !store_->isOpen()) return false;
  // 必须是完整详情行（有题面或代码模板），不能把 putList 摘要行当成详情。
  QSqlQuery query(store_->database());
  query.prepare(
      QStringLiteral("SELECT fetched_at, description, translated_content, code_snippets_json,"
                     " examples_json FROM problem_cache WHERE title_slug = ?"));
  query.addBindValue(titleSlug);
  if (!query.exec() || !query.next()) return false;
  const QString description = query.value(1).toString();
  const QString translated = query.value(2).toString();
  const QString snippets = query.value(3).toString();
  if (description.isEmpty() && translated.isEmpty() &&
      (snippets.isEmpty() || snippets == QLatin1String("[]")))
    return false;
  // M3 迁移：v1 格式 examples_json（纯输入字符串数组，无期望输出）视为过期，
  // 触发一次重新拉取以经 exampleTestcaseList + <pre> 解析回填期望输出（AC-05）。
  // v2（[{"input","output"}]）无论输出是否为空都视为已迁移，避免反复刷新。
  const QString examplesJson = query.value(4).toString();
  if (!examplesJson.isEmpty()) {
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(examplesJson.toUtf8(), &pe);
    if (pe.error == QJsonParseError::NoError && doc.isArray() && !doc.array().isEmpty()) {
      const QJsonValue first = doc.array().first();
      if (!first.isObject()) return false;  // v1 字符串数组 → 需要刷新
    }
  }
  QDateTime fetched;
  if (!parseIso(query.value(0).toString(), &fetched)) return false;
  return fetched.secsTo(QDateTime::currentDateTimeUtc()) < maxAgeHours * 3600;
}

bool ProblemCache::clear() {
  if (!store_ || !store_->isOpen()) return false;
  if (!store_->exec(QStringLiteral("DELETE FROM problem_cache"))) return false;
  // v1/v2 两个时代的 freshness 键都清掉
  return store_->exec(
      QStringLiteral("DELETE FROM settings WHERE key IN ('problem_list_fetched_at', "
                     "'problem_list_fetched_at_v2')"));
}

QByteArray ProblemCache::tagsToJson(const QVector<ProblemTag>& tags) {
  QJsonArray arr;
  for (const ProblemTag& t : tags) {
    arr.append(
        QJsonObject{{"slug", t.slug}, {"name", t.name}, {"translatedName", t.translatedName}});
  }
  return QJsonDocument(arr).toJson(QJsonDocument::Compact);
}

QVector<ProblemTag> ProblemCache::tagsFromJson(const QByteArray& json) {
  QVector<ProblemTag> tags;
  QJsonParseError pe;
  const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
  if (pe.error != QJsonParseError::NoError) return tags;
  const QJsonArray arr = doc.array();
  tags.reserve(arr.size());
  for (const auto& v : arr) {
    const QJsonObject o = v.toObject();
    ProblemTag t;
    t.slug = o.value("slug").toString();
    t.name = o.value("name").toString();
    t.translatedName = o.value("translatedName").toString();
    tags.push_back(std::move(t));
  }
  return tags;
}

QByteArray ProblemCache::snippetsToJson(const QVector<CodeSnippet>& snippets) {
  QJsonArray arr;
  for (const CodeSnippet& s : snippets) {
    arr.append(QJsonObject{{"lang", s.lang}, {"langSlug", s.langSlug}, {"code", s.code}});
  }
  return QJsonDocument(arr).toJson(QJsonDocument::Compact);
}

QVector<CodeSnippet> ProblemCache::snippetsFromJson(const QByteArray& json) {
  QVector<CodeSnippet> snippets;
  QJsonParseError pe;
  const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
  if (pe.error != QJsonParseError::NoError) return snippets;
  const QJsonArray arr = doc.array();
  snippets.reserve(arr.size());
  for (const auto& v : arr) {
    const QJsonObject o = v.toObject();
    CodeSnippet s;
    s.lang = o.value("lang").toString();
    s.langSlug = o.value("langSlug").toString();
    s.code = o.value("code").toString();
    snippets.push_back(std::move(s));
  }
  return snippets;
}

QString ProblemCache::examplesToJson(const QVector<ProblemExample>& examples) {
  QJsonArray arr;
  for (const ProblemExample& e : examples) {
    arr.append(QJsonObject{{"input", e.input}, {"output", e.output}});
  }
  return QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

QVector<ProblemExample> ProblemCache::examplesFromJson(const QString& examplesJson) {
  QVector<ProblemExample> examples;
  if (examplesJson.isEmpty()) return examples;
  QJsonParseError pe;
  const QJsonDocument doc = QJsonDocument::fromJson(examplesJson.toUtf8(), &pe);
  if (pe.error != QJsonParseError::NoError || !doc.isArray()) return examples;
  const QJsonArray arr = doc.array();
  examples.reserve(arr.size());
  for (const auto& v : arr) {
    ProblemExample e;
    if (v.isObject()) {
      // v2：[{"input","output"}]
      const QJsonObject o = v.toObject();
      e.input = o.value("input").toString();
      e.output = o.value("output").toString();
    } else {
      // v1 兼容：纯输入字符串数组
      e.input = v.toString();
    }
    examples.push_back(std::move(e));
  }
  return examples;
}

QString ProblemCache::examplesToSample(const QString& examplesJson) {
  const QVector<ProblemExample> examples = examplesFromJson(examplesJson);
  for (const ProblemExample& e : examples) {
    if (!e.input.isEmpty()) return e.input;
  }
  return {};
}

}  // namespace alg
