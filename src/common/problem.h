#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

// 题目领域数据结构（TDD 6.2 / 6.12.1）。全部为值类型，Provider 解析填充。

namespace alg {

struct ProblemTag {
  QString slug;
  QString name;
  QString translatedName;  // cn 站点可空
};

struct Problem {
  QString frontendId;  // "1"
  QString title;       // 英文标题
  QString titleCn;     // 中文标题（cn 站点；空 = 回退英文）
  QString titleSlug;   // 唯一标识，URL / 工作区路径用
  QString difficulty;  // easy / medium / hard（空 = 未知）
  QVector<ProblemTag> tags;
  QString status;         // 做题状态："AC"/"NOT_STARTED"/"TRIED"；空 = 未知（列表接口 status 字段，null 记空串）
  bool paidOnly = false;  // 列表接口会员标记；社区版仅保留摘要并阻断详情与提交

  bool isValid() const { return !titleSlug.isEmpty(); }
  // 展示标题：cn 有中文用中文，否则英文（PRD 8.1 V1.4）。
  QString displayTitle() const { return titleCn.isEmpty() ? title : titleCn; }
};

// 搜索 / 分页查询（TDD 6.2 IProblemProvider::ProblemQuery）。
// 关键词/难度/标签筛选在客户端 ProblemFilterModel 完成，服务端 filters 恒为空（见 leetcode_provider.cpp）。
struct ProblemQuery {
  int offset = 0;
  int limit = 100;
};

struct ProblemListPage {
  int totalNum = 0;
  QVector<Problem> problems;
  bool hasMore = false;  // 分页标志（仅日志参考，终止条件以 skip>=total 为准）
};

// 全量做题状态条目（V1.9 快路径：/api/problems/all/ 单请求快照）。
// status 取值与列表契约一致："AC" / "TRIED" / 空（未开始）。
// 后四个字段供 slug 差分补新题（勿插到 status 前面，以免破坏既有花括号初始化）。
struct ProblemStatusItem {
  QString frontendId;
  QString status;
  QString titleSlug;
  QString title;
  QString difficulty;  // easy / medium / hard
  bool paidOnly = false;
};

// 状态快照整页结果（V1.9）：items 为解析出的条目；ok=false 表示请求失败/响应不可解析。
// 新增题用 titleSlug 与本地缓存做集合差分，不用 num_total 减行数。
struct ProblemStatusPage {
  QVector<ProblemStatusItem> items;
  int totalNum = 0;
  bool ok = false;
};

struct CodeSnippet {
  QString lang;
  QString langSlug;
  QString code;
};

// 一组题目示例（输入 / 期望输出）。
// 输入来自 questionData 的 exampleTestcaseList / sampleTestCase；
// 期望输出从题面 HTML 的示例块解析（M3 联调回填，见 TDD 6.2.1）。
struct ProblemExample {
  QString input;
  QString output;
};

struct ProblemDetail {
  QString questionId;  // 数字字符串，提交接口需要
  QString frontendId;
  QString title;
  QString titleSlug;
  QString translatedTitle;  // cn 站点可空
  QString difficulty;
  QString content;  // HTML
  QString translatedContent;
  QString sampleTestCase;  // 首组示例，TestDriver 种子
  QString metaData;        // JSON 字符串（TestDriverGenerator 关键输入，见 6.4.3）
  QVector<CodeSnippet> codeSnippets;
  QVector<ProblemTag> tags;
  QVector<ProblemExample> examples;  // 示例用例（输入 + 期望输出）
  QString status;       // 做题状态（详情行由缓存 status 列回填，可空）
  bool paidOnly = false;  // 会员题标记；社区版只用于阻断，不缓存其题面

  bool isValid() const { return !questionId.isEmpty() && !titleSlug.isEmpty(); }
};

}  // namespace alg
