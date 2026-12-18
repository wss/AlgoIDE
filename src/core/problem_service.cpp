#include "core/problem_service.h"

#include <QFutureWatcher>
#include <QSet>

#include "common/error_codes.h"
#include "core/problem_cache.h"
#include "infra/log_service.h"

namespace alg {

namespace {
// 新题超过该数量时回退全量 GraphQL 分页（差分页太多不如一次拉满）。
constexpr int kIncrementalMaxNew = 300;

Problem problemFromStatusItem(const ProblemStatusItem& item) {
  Problem p;
  p.frontendId = item.frontendId;
  p.titleSlug = item.titleSlug;
  // 旧客户端/局部响应可能缺标题；用 slug 明确兜底，避免 NULL 写入导致整条新题丢失。
  p.title = item.title.isEmpty() ? item.titleSlug : item.title;
  p.status = item.status;
  p.difficulty = item.difficulty;
  p.paidOnly = item.paidOnly;
  return p;
}
}  // namespace

ProblemService::ProblemService(IProblemProvider* provider, ProblemCache* cache, QObject* parent)
    : QObject(parent), provider_(provider), cache_(cache) {}

void ProblemService::refreshList(bool force) {
  if (listRequestInFlight_ || !provider_) return;
  pendingForce_ = force;
  // 有缓存：立刻展示本地列表（秒开），后台走状态快照 + slug 差分。
  if (cache_ && cache_->problemCount() > 0) {
    emitCachedList();
    refreshStatusAndMaybeIncrement();
    return;
  }
  fetchListInternal();
}

void ProblemService::openProblem(const QString& titleSlug) {
  if (titleSlug.isEmpty()) return;
  // RC-2：必须早于内存/持久详情命中，防止旧版本缓存绕过会员内容边界。
  if (isPaidOnly(titleSlug)) {
    blockPaidContent(titleSlug);
    return;
  }
  if (!provider_) return;
  if (detailCache_.contains(titleSlug)) {
    LOG_DEBUG("detail cache hit: {}", titleSlug.toStdString());
    emit detailReady(detailCache_.value(titleSlug));
    return;
  }
  // 持久缓存新鲜命中：读库并升入内存缓存。
  if (cache_ && cache_->isDetailFresh(titleSlug)) {
    const auto detail = cache_->detail(titleSlug);
    if (detail.isValid()) {
      detailCache_.insert(titleSlug, detail);
      emit detailReady(detail);
      return;
    }
  }
  if (detailWatchers_.contains(titleSlug)) return;  // 已在途
  fetchDetailInternal(titleSlug);
}

const ProblemDetail* ProblemService::cachedDetail(const QString& titleSlug) const {
  const auto it = detailCache_.constFind(titleSlug);
  return it == detailCache_.cend() ? nullptr : &it.value();
}

bool ProblemService::isPaidOnly(const QString& titleSlug) const {
  return paidSlugs_.contains(titleSlug) || (cache_ && cache_->isPaidOnly(titleSlug));
}

void ProblemService::blockPaidContent(const QString& titleSlug) {
  paidSlugs_.insert(titleSlug);
  detailCache_.remove(titleSlug);
  LOG_INFO("paid content blocked; use official problem page: {}", titleSlug.toStdString());
  emit paidContentBlocked(titleSlug);
}

void ProblemService::rememberPaidProblems(const QVector<Problem>& problems) {
  for (const Problem& problem : problems) {
    if (problem.paidOnly)
      paidSlugs_.insert(problem.titleSlug);
    else
      paidSlugs_.remove(problem.titleSlug);
  }
}

// 状态快照 + 增量判定（V1.9）：
// 1) /api/problems/all/ 单请求刷做题状态（✅；匿名全空时保护不清缓存）；
// 2) 按 titleSlug 差分，只 upsert 新题（≤kIncrementalMaxNew），过多则全量 GraphQL；
// 3) 无新题且状态确有变化 → 再发缓存列表；无变化不再整表重读和刷新 UI。
void ProblemService::refreshStatusAndMaybeIncrement() {
  listRequestInFlight_ = true;
  if (!statusWatcher_) {
    statusWatcher_ = new QFutureWatcher<ProblemStatusPage>(this);
    connect(statusWatcher_, &QFutureWatcher<ProblemStatusPage>::finished, this, [this]() {
      // watcher 持有整份 4500+ 条结果；取出后立即释放，避免快照常驻到服务析构。
      QFutureWatcher<ProblemStatusPage>* watcher = statusWatcher_;
      statusWatcher_ = nullptr;
      const ProblemStatusPage page = watcher->result();
      watcher->deleteLater();

      if (page.ok) {
        int updatedStatusCount = 0;
        if (!page.items.isEmpty()) {
          bool anySolved = false;
          for (const ProblemStatusItem& item : page.items) {
            if (!item.status.isEmpty()) {
              anySolved = true;
              break;
            }
          }
          if (anySolved || !cache_->hasAnyStatus()) {
            updatedStatusCount = cache_->updateStatuses(page.items);
            LOG_INFO("problem status refresh applied: {} rows", updatedStatusCount);
          } else {
            LOG_WARN("status refresh looks anonymous (all empty), keep cached ✅ marks");
          }
        }

        const QSet<QString> known = cache_->titleSlugs();
        QVector<Problem> newcomers;
        newcomers.reserve(16);
        for (const ProblemStatusItem& item : page.items) {
          if (item.titleSlug.isEmpty() || known.contains(item.titleSlug)) continue;
          newcomers.push_back(problemFromStatusItem(item));
        }
        if (!newcomers.isEmpty() && newcomers.size() <= kIncrementalMaxNew) {
          LOG_INFO("incremental upsert: {} new problems", newcomers.size());
          pendingNewcomerStatus_.clear();
          QVector<QString> slugs;
          slugs.reserve(newcomers.size());
          for (const Problem& p : newcomers) {
            pendingNewcomerStatus_.insert(p.titleSlug, p.status);
            slugs.push_back(p.titleSlug);
          }
          cache_->putList(newcomers);
          emitCachedList();
          fetchNewcomerSummaries(slugs);
          return;
        }
        if (newcomers.size() > kIncrementalMaxNew) {
          LOG_INFO("too many new problems ({}), fallback to full fetch", newcomers.size());
          fetchListInternal();
          return;
        }
        listRequestInFlight_ = false;
        if (updatedStatusCount == 0) return;
        emitCachedList();
        return;
      }
      // 状态接口不可用：force 且缓存不新鲜 → 全量兜底；否则保留已展示的缓存。
      LOG_WARN("status refresh failed, fallback to cached data");
      if (pendingForce_ && cache_ && !cache_->isListFresh()) {
        fetchListInternal();
        return;
      }
      listRequestInFlight_ = false;
    });
  }
  statusWatcher_->setFuture(provider_->fetchAllProblemStatus());
}

void ProblemService::fetchNewcomerSummaries(const QVector<QString>& slugs) {
  // REST 已给出会员标记时，不请求会员题摘要或详情；其列表元数据已在前一步落库。
  QVector<QString> freeSlugs;
  freeSlugs.reserve(slugs.size());
  for (const QString& slug : slugs) {
    if (isPaidOnly(slug)) {
      LOG_INFO("paid newcomer summary skipped: {}", slug.toStdString());
      pendingNewcomerStatus_.remove(slug);
    } else {
      freeSlugs.push_back(slug);
    }
  }
  if (freeSlugs.isEmpty()) {
    pendingNewcomerStatus_.clear();
    listRequestInFlight_ = false;
    emitCachedList();
    return;
  }
  if (!summaryWatcher_) {
    summaryWatcher_ = new QFutureWatcher<ProblemSummaryResult>(this);
    connect(summaryWatcher_, &QFutureWatcher<ProblemSummaryResult>::finished, this, [this]() {
      listRequestInFlight_ = false;
      const ProblemSummaryResult result = summaryWatcher_->result();
      if (!result.problems.isEmpty() && cache_) {
        QVector<Problem> summaries = result.problems;
        for (Problem& p : summaries) {
          if (p.status.isEmpty()) p.status = pendingNewcomerStatus_.value(p.titleSlug);
        }
        cache_->putList(summaries);
      }
      if (!result.failedSlugs.isEmpty()) {
        LOG_WARN("newcomer summaries incomplete: {}/{} failed; keep REST metadata",
                 result.failedSlugs.size(), result.failedSlugs.size() + result.problems.size());
      }
      pendingNewcomerStatus_.clear();
      emitCachedList();
      // 局部失败只保留 REST 摘要；真正的传输/临时服务端失败合并提示一次，而非逐条弹错。
      if (result.attempted && result.problems.isEmpty() && result.retryableFailure)
        emit networkFailed(static_cast<int>(err::Code::Network));
    });
  }
  summaryWatcher_->setFuture(provider_->fetchProblemSummaries(freeSlugs));
}

void ProblemService::emitCachedList() {
  if (!cache_) return;
  const auto problems = cache_->list();
  if (!problems.isEmpty()) {
    rememberPaidProblems(problems);
    emit listReady(ProblemListPage{static_cast<int>(problems.size()), problems});
    return;
  }
  fetchListInternal();
}

void ProblemService::fetchListInternal() {
  listRequestInFlight_ = true;
  if (!listWatcher_) {
    listWatcher_ = new QFutureWatcher<ProblemListFetchResult>(this);
    connect(listWatcher_, &QFutureWatcher<ProblemListFetchResult>::finished, this, [this]() {
      listRequestInFlight_ = false;
      ProblemListFetchResult result = listWatcher_->result();
      rememberPaidProblems(result.problems);
      // complete=true 才覆盖写缓存（H2：不完整结果不覆盖既有全量缓存）。
      if (result.complete) {
        // 避免在 UI 线程重复读库一次：完整拉满时直接用 result 发 UI，
        // 同时再写缓存（putList 已加事务，减少卡顿）。
        if (cache_) cache_->putList(result.problems);
        emit listReady(ProblemListPage{static_cast<int>(result.problems.size()), result.problems});
        return;
      }
      // 不完整但有部分结果：展示部分结果 + 提示网络失败；
      // 仅当本地缓存为空时落库兜底（避免「永远无缓存」且不破坏 H2）。
      if (!result.problems.isEmpty()) {
        if (cache_) {
          if (cache_->list().isEmpty()) cache_->putList(result.problems);
          emitCachedList();
        } else {
          rememberPaidProblems(result.problems);
          emit listReady(
              ProblemListPage{static_cast<int>(result.problems.size()), result.problems});
        }
        emit networkFailed(static_cast<int>(err::Code::Network));
        return;
      }
      // 完全失败/空响应：读缓存兜底（离线浏览，AC-03）；仍发 networkFailed 以便 UI 提示重试。
      if (cache_) {
        const auto cached = cache_->list();
        if (!cached.isEmpty()) {
          emit listReady(ProblemListPage{static_cast<int>(cached.size()), cached});
          emit networkFailed(static_cast<int>(err::Code::Network));
          return;
        }
      }
      emit networkFailed(static_cast<int>(err::Code::Network));
    });
  }
  // M8：拉取进度经信号转发（回调在 Provider 工作线程触发，emit 跨线程走 QueuedConnection）。
  provider_->setListProgressCallback(
      [this](int fetched, int total) { emit listProgress(fetched, total); });
  listWatcher_->setFuture(provider_->fetchAllProblems());
}

void ProblemService::fetchDetailInternal(const QString& titleSlug) {
  auto* watcher = new QFutureWatcher<ProblemDetail>(this);
  detailWatchers_.insert(titleSlug, watcher);
  connect(watcher, &QFutureWatcher<ProblemDetail>::finished, this, [this, watcher, titleSlug]() {
    detailWatchers_.remove(titleSlug);
    const auto detail = watcher->result();
    watcher->deleteLater();
    if (detail.paidOnly) {
      if (cache_) cache_->setPaidOnly(titleSlug);
      blockPaidContent(titleSlug);
      return;
    }
    if (detail.isValid()) {
      detailCache_.insert(titleSlug, detail);
      if (cache_) cache_->putDetail(detail);
      emit detailReady(detail);
      return;
    }
    // 远端失败：读持久缓存兜底。
    if (cache_) {
      const auto cached = cache_->detail(titleSlug);
      if (cached.isValid()) {
        detailCache_.insert(titleSlug, cached);
        emit detailReady(cached);
        return;
      }
    }
    emit networkFailed(static_cast<int>(err::Code::Network));
  });
  watcher->setFuture(provider_->fetchProblemDetail(titleSlug));
}

}  // namespace alg
