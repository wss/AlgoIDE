#pragma once

#include <QSet>
#include <QVector>

#include "common/problem.h"

namespace alg {

class SqliteStore;

// 题目缓存（TDD 6.3 / 8.2）：problem_cache 表读写、24h 刷新策略。
// 在线拉取成功后写入；离线时由 ProblemService 读取兜底。
class ProblemCache {
 public:
  explicit ProblemCache(SqliteStore* store);

  QVector<Problem> list() const;
  // 供上层在后台线程写缓存时使用（同一 sqlite 文件，给每个线程独立连接）。
  QString dbPath() const;
  bool putList(const QVector<Problem>& problems);
  // 缓存中的题目行数（空库判定 / 首次全量拉取）。
  int problemCount() const;
  // V1.9 快路径：本地已有 title_slug 集合，与 REST 快照做差分检测新题。
  QSet<QString> titleSlugs() const;
  // 缓存中是否存在任何非空做题状态（✅ 标记保护：匿名状态快刷全空时不清已有 ✅）
  bool hasAnyStatus() const;
  // V1.9 状态快刷：仅更新缓存中已存在且状态变化的行，返回实际更新行数。
  // SQL NULL 与空串等价；无变化时不启动事务，有变化时事务批量执行并支持失败回滚。
  int updateStatuses(const QVector<ProblemStatusItem>& items);

  // 返回缓存详情；未命中/解析失败时返回 isValid() == false。
  ProblemDetail detail(const QString& titleSlug) const;
  bool hasDetail(const QString& titleSlug) const;
  bool putDetail(const ProblemDetail& detail);
  // 仅读取摘要中的会员标记；社区版据此在任何详情缓存命中前阻断。
  bool isPaidOnly(const QString& titleSlug) const;
  // 远端详情首次暴露会员标记时，给已有摘要行补标，防止重启后读取旧题面。
  bool setPaidOnly(const QString& titleSlug, bool paidOnly = true);

  bool isListFresh() const;
  bool isDetailFresh(const QString& titleSlug, int maxAgeHours = 24) const;

  // 列表新鲜度间隔（分钟），默认 24*60。isListFresh 据此判断（A-F10，缓存间隔可配置）。
  void setListFreshnessMinutes(int minutes);

  bool clear();

 private:
  static QByteArray tagsToJson(const QVector<ProblemTag>& tags);
  static QVector<ProblemTag> tagsFromJson(const QByteArray& json);
  static QByteArray snippetsToJson(const QVector<CodeSnippet>& snippets);
  static QVector<CodeSnippet> snippetsFromJson(const QByteArray& json);
  // examples_json：v2 为 [{"input","output"}, ...]（M3）；v1 为纯输入字符串数组（兼容）。
  static QString examplesToJson(const QVector<ProblemExample>& examples);
  static QVector<ProblemExample> examplesFromJson(const QString& examplesJson);
  static QString examplesToSample(const QString& examplesJson);

  SqliteStore* store_ = nullptr;
  int listFreshnessMinutes_ = 24 * 60;  // 默认 24 小时（A-F10）
};

}  // namespace alg
