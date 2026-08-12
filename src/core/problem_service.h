#pragma once

#include <QHash>
#include <QObject>

#include "common/problem.h"
#include "core/problem_provider.h"

// 题目服务（TDD 6.12.2 core/problem_service）。
// 编排 Provider + 缓存：列表刷新、详情打开（带缓存命中）；
// 异步结果一律经信号回 UI 线程（QueuedConnection，TDD 6.12.4）。
// 传入 ProblemCache 后启用持久化缓存：在线成功写库，离线读取兜底（TDD 6.3）。

namespace alg {

class ProblemCache;

class ProblemService : public QObject {
  Q_OBJECT
 public:
  explicit ProblemService(IProblemProvider* provider, ProblemCache* cache = nullptr,
                          QObject* parent = nullptr);

  // 刷新题目列表（分页取数，缓存替换）。
  void refreshList();
  // 打开题目详情：缓存命中直接发 detailReady，否则拉取。
  void openProblem(const QString& titleSlug);

  const ProblemDetail* cachedDetail(const QString& titleSlug) const;

 signals:
  void listReady(alg::ProblemListPage page);
  void detailReady(alg::ProblemDetail detail);
  void networkFailed(int errorCode);

 private:
  void fetchListInternal();
  void fetchDetailInternal(const QString& titleSlug);

  IProblemProvider* provider_ = nullptr;
  ProblemCache* cache_ = nullptr;
  QFutureWatcher<ProblemListPage>* listWatcher_ = nullptr;
  QHash<QString, QFutureWatcher<ProblemDetail>*> detailWatchers_;
  QHash<QString, ProblemDetail> detailCache_;
  bool listRequestInFlight_ = false;
};

}  // namespace alg
