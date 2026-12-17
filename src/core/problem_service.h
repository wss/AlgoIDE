#pragma once

#include <QFutureWatcher>
#include <QHash>
#include <QObject>
#include <QSet>

#include "common/problem.h"
#include "core/problem_provider.h"

// 题目服务（TDD 6.12.2 core/problem_service）。
// 编排 Provider + 缓存：列表刷新、详情打开（带缓存命中）；
// 异步结果一律经信号回 UI 线程（QueuedConnection，TDD 6.12.4）。
// 传入 ProblemCache 后启用持久化缓存：在线成功写库，离线读取兜底（TDD 6.3）。
// V1.9 快路径：有缓存时立刻发本地列表，后台 GET /api/problems/all/ 刷 ✅，
// 按 titleSlug 差分只补新题；全量 GraphQL 分页仅在空库或新题过多时执行。

namespace alg {

class ProblemCache;

class ProblemService : public QObject {
  Q_OBJECT
 public:
  explicit ProblemService(IProblemProvider* provider, ProblemCache* cache = nullptr,
                          QObject* parent = nullptr);

  // 刷新题目列表。
  // force=true：状态快照失败且缓存不新鲜时才回退全量 GraphQL；有缓存不再盲目全量。
  void refreshList(bool force = false);
  // 打开题目详情：缓存命中直接发 detailReady，否则拉取。
  void openProblem(const QString& titleSlug);

  const ProblemDetail* cachedDetail(const QString& titleSlug) const;
  bool isPaidOnly(const QString& titleSlug) const;

 signals:
  void listReady(alg::ProblemListPage page);
  void detailReady(alg::ProblemDetail detail);
  void paidContentBlocked(const QString& titleSlug);
  void networkFailed(int errorCode);
  // 拉取进度（M8）：(已拉取数, total；total 未知为 -1)。
  void listProgress(int fetched, int total);

 private:
  void fetchListInternal();
  void refreshStatusAndMaybeIncrement();
  void fetchNewcomerSummaries(const QVector<QString>& slugs);
  void fetchDetailInternal(const QString& titleSlug);
  void emitCachedList();
  void rememberPaidProblems(const QVector<Problem>& problems);
  void blockPaidContent(const QString& titleSlug);

  IProblemProvider* provider_ = nullptr;
  ProblemCache* cache_ = nullptr;
  QFutureWatcher<ProblemListFetchResult>* listWatcher_ = nullptr;
  QFutureWatcher<ProblemStatusPage>* statusWatcher_ = nullptr;
  QFutureWatcher<ProblemSummaryResult>* summaryWatcher_ = nullptr;
  QHash<QString, QFutureWatcher<ProblemDetail>*> detailWatchers_;
  QHash<QString, ProblemDetail> detailCache_;
  QSet<QString> paidSlugs_;
  QHash<QString, QString> pendingNewcomerStatus_;
  bool listRequestInFlight_ = false;
  bool pendingForce_ = false;
};

}  // namespace alg
