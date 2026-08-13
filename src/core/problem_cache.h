#pragma once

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
  bool putList(const QVector<Problem>& problems);

  // 返回缓存详情；未命中/解析失败时返回 isValid() == false。
  ProblemDetail detail(const QString& titleSlug) const;
  bool hasDetail(const QString& titleSlug) const;
  bool putDetail(const ProblemDetail& detail);

  bool isListFresh(int maxAgeHours = 24) const;
  bool isDetailFresh(const QString& titleSlug, int maxAgeHours = 24) const;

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
};

}  // namespace alg
