#include "core/problem_service.h"

#include <QFutureWatcher>

#include "common/error_codes.h"
#include "core/problem_cache.h"
#include "infra/log_service.h"

namespace alg {

ProblemService::ProblemService(IProblemProvider* provider, ProblemCache* cache, QObject* parent)
    : QObject(parent), provider_(provider), cache_(cache) {}

void ProblemService::refreshList() {
  if (listRequestInFlight_ || !provider_) return;
  // 缓存 24h 内新鲜：直接发缓存列表，避免无谓请求（TDD 6.3）。
  if (cache_ && cache_->isListFresh()) {
    const auto problems = cache_->list();
    if (!problems.isEmpty()) {
      emit listReady(ProblemListPage{0, problems});
      return;
    }
  }
  fetchListInternal();
}

void ProblemService::openProblem(const QString& titleSlug) {
  if (titleSlug.isEmpty() || !provider_) return;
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

void ProblemService::fetchListInternal() {
  listRequestInFlight_ = true;
  if (!listWatcher_) {
    listWatcher_ = new QFutureWatcher<ProblemListPage>(this);
    connect(listWatcher_, &QFutureWatcher<ProblemListPage>::finished, this, [this]() {
      listRequestInFlight_ = false;
      const auto page = listWatcher_->result();
      if (!page.problems.isEmpty()) {
        if (cache_) cache_->putList(page.problems);
        emit listReady(page);
        return;
      }
      // 在线失败/空响应：读缓存兜底（离线浏览，AC-03）；仍发 networkFailed 以便 UI 提示重试。
      if (cache_) {
        const auto problems = cache_->list();
        if (!problems.isEmpty()) {
          emit listReady(ProblemListPage{0, problems});
          emit networkFailed(static_cast<int>(err::Code::Network));
          return;
        }
      }
      emit networkFailed(static_cast<int>(err::Code::Network));
    });
  }
  listWatcher_->setFuture(provider_->fetchProblems(ProblemQuery{}));
}

void ProblemService::fetchDetailInternal(const QString& titleSlug) {
  auto* watcher = new QFutureWatcher<ProblemDetail>(this);
  detailWatchers_.insert(titleSlug, watcher);
  connect(watcher, &QFutureWatcher<ProblemDetail>::finished, this, [this, watcher, titleSlug]() {
    detailWatchers_.remove(titleSlug);
    const auto detail = watcher->result();
    watcher->deleteLater();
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
