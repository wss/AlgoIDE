#include "providers/leetcode/leetcode_provider.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QList>
#include <QPromise>

#include <QtConcurrent/QtConcurrent>

#include <algorithm>
#include <memory>

#include "infra/log_service.h"
#include "infra/network_client.h"
#include "providers/leetcode/leetcode_dto.h"

namespace alg::lc {

namespace {

constexpr int kFetchPageSize = 100;   // GraphQL 单页上限（实测 100 可用）
constexpr int kFetchConcurrency = 4;  // 每波并发页数（限速友好：45 页 ≈ 12 波）

// GraphQL 查询体模板
QJsonDocument graphqlBody(const char* operationName, const char* query,
                          const QJsonObject& variables) {
  return QJsonDocument(QJsonObject{
      {"operationName", operationName},
      {"query", query},
      {"variables", variables},
  });
}

// 题号排序：纯数字题号按数值升序在前，非数字题号（LCP/剑指等）字典序在后
bool problemIdLess(const Problem& a, const Problem& b) {
  bool aOk = false;
  bool bOk = false;
  const int ai = a.frontendId.toInt(&aOk);
  const int bi = b.frontendId.toInt(&bOk);
  if (aOk && bOk) return ai < bi;
  if (aOk != bOk) return aOk;  // 数字题号在前
  return a.frontendId < b.frontendId;
}

// fetchAllProblems 的波次状态与递归（命名函数，避免 lambda 自引用类型推导问题）。
// 说明：Qt 6.8 的 QFuture::then 不解包嵌套 future，波次链用"void 续延 + QPromise
// 手动收尾"实现；whenAll 返回 QFuture<QList<QFuture<T>>>（future 序列），续延内
// 逐个取 result()（whenAll 完成时均已就绪）。
struct FetchAllState {
  LeetCodeProvider* provider = nullptr;
  QVector<Problem> all;
  int total = -1;  // -1 = 未知（首波全部失败）
  int nextSkip = 0;
  std::function<void(int, int)> progressCb;  // 每波后回调（M8，拷贝自 Provider）
};

// 收尾：按题号排序 + 按 titleSlug 去重后返回（complete 表示是否完整拉满）。
void finishFetchAll(const std::shared_ptr<FetchAllState>& s,
                    const std::shared_ptr<QPromise<ProblemListFetchResult>>& promise,
                    bool complete) {
  std::sort(s->all.begin(), s->all.end(), problemIdLess);
  // 失败页不并入结果，重试成功只会补一次，通常无重复；std::unique 兜底（同 titleSlug 相邻）。
  s->all.erase(std::unique(s->all.begin(), s->all.end(),
                           [](const Problem& a, const Problem& b) {
                             return a.titleSlug == b.titleSlug;
                           }),
               s->all.end());
  ProblemListFetchResult r;
  r.problems = s->all;
  r.complete = complete;
  promise->addResult(r);
  promise->finish();
}

void fetchAllBatch(const std::shared_ptr<FetchAllState>& s,
                   const std::shared_ptr<QPromise<ProblemListFetchResult>>& promise,
                   const QVector<int>& skips, bool isRetry);

// 首波：从 nextSkip 起推进 kFetchConcurrency 页。
void fetchAllWave(const std::shared_ptr<FetchAllState>& s,
                  const std::shared_ptr<QPromise<ProblemListFetchResult>>& promise) {
  QVector<int> skips;
  skips.reserve(kFetchConcurrency);
  for (int i = 0; i < kFetchConcurrency; ++i) {
    skips << s->nextSkip;
    s->nextSkip += kFetchPageSize;
  }
  fetchAllBatch(s, promise, skips, /*isRetry=*/false);
}

// 拉取一批指定 offset（isRetry=true 表示对失败页的补拉）；失败页（totalNum<=0）不并入结果。
void fetchAllBatch(const std::shared_ptr<FetchAllState>& s,
                   const std::shared_ptr<QPromise<ProblemListFetchResult>>& promise,
                   const QVector<int>& skips, bool isRetry) {
  QList<QFuture<ProblemListPage>> batch;
  batch.reserve(skips.size());
  for (int skip : skips) {
    ProblemQuery q;
    q.offset = skip;
    q.limit = kFetchPageSize;
    batch << s->provider->fetchProblems(q);
  }
  // 注意：whenAll 内部对每个 future 调 then()（非 const），必须传非常量迭代器
  QtFuture::whenAll(batch.begin(), batch.end())
      .then([s, promise, skips, isRetry](const QList<QFuture<ProblemListPage>>& futures) {
        QVector<int> failed;
        bool anyHasMore = false;
        for (int i = 0; i < futures.size(); ++i) {
          const ProblemListPage page = futures.at(i).result();
          if (page.totalNum > 0) {
            s->total = page.totalNum;  // 每页都携带 total
            s->all += page.problems;
            anyHasMore = anyHasMore || page.hasMore;
          } else {
            failed << skips.at(i);  // 失败页：记录 offset，稍后重试一次
            LOG_WARN("lc fetch all problems: page failed at offset {}", skips.at(i));
          }
        }
        // M8：每波结束后回调拉取进度（total 未知传 -1）
        if (s->progressCb)
          s->progressCb(s->all.size(), s->total < 0 ? -1 : s->total);
        const bool fetchedAll = s->total > 0 && s->nextSkip >= s->total;
        LOG_INFO("lc fetch all problems: progress={}/{} hasMore={} failed={}",
                 s->all.size(), s->total < 0 ? -1 : s->total, anyHasMore, failed.size());

        if (failed.isEmpty()) {
          // 无失败页：已拉满则完整收尾，否则接下一波
          if (fetchedAll)
            finishFetchAll(s, promise, /*complete=*/true);
          else
            fetchAllWave(s, promise);
          return;
        }
        // 有失败页：未重试过 → 对该批失败 offset 重试一次；仍失败 → 停止（complete=false）。
        if (!isRetry) {
          fetchAllBatch(s, promise, failed, /*isRetry=*/true);
          return;
        }
        finishFetchAll(s, promise, /*complete=*/false);
      });
}

const char* kListQuery =
    "query problemsetQuestionList($categorySlug: String, $limit: Int, "
    "$skip: Int, $filters: QuestionListFilterInput) { "
    "problemsetQuestionList(categorySlug: $categorySlug, limit: $limit, "
    "skip: $skip, filters: $filters) { total hasMore questions { "
    "frontendQuestionId title titleCn titleSlug difficulty paidOnly status "
    "topicTags { slug name nameTranslated } } } }";

const char* kDetailQuery =
    "query questionData($titleSlug: String!) { question(titleSlug: $titleSlug) { "
    "questionId questionFrontendId title titleSlug translatedTitle difficulty isPaidOnly "
    "content translatedContent sampleTestCase exampleTestcaseList metaData "
    "codeSnippets { lang langSlug code } topicTags { slug name translatedName } } }";

const char* kTitleQuery =
    "query questionTitle($titleSlug: String!) { question(titleSlug: $titleSlug) { "
    "questionFrontendId title titleSlug translatedTitle difficulty isPaidOnly "
    "topicTags { slug name translatedName } } }";

// 从 GraphQL 响应取 data 并解析（失败返回空对象）。
// HTTP 失败也先读 errors.message；只记录 operation、slug/offset 和脱敏摘要，不记录正文或会话。
QJsonObject parseData(const HttpResponse& r, const char* operation, const QString& context = {}) {
  QJsonParseError pe;
  const QJsonDocument doc = QJsonDocument::fromJson(r.body, &pe);
  const QJsonObject root = pe.error == QJsonParseError::NoError ? doc.object() : QJsonObject{};
  const QString graphqlErrors = graphqlErrorSummary(root);
  if (r.errorCode != err::Code::Ok || !graphqlErrors.isEmpty()) {
    LOG_WARN("lc graphql failed: op={} context={} http={} error={} graphql_errors={}",
             operation, context.toStdString(), r.httpStatus, r.error.toStdString(),
             graphqlErrors.toStdString());
    return {};
  }
  if (pe.error != QJsonParseError::NoError) {
    LOG_WARN("lc response invalid json: op={} context={} bytes={} error={}", operation,
             context.toStdString(), r.body.size(), pe.errorString().toStdString());
    return {};
  }
  return root.value(QStringLiteral("data")).toObject();
}

}  // namespace

LeetCodeProvider::LeetCodeProvider(INetworkClient* client, Site site)
    : client_(client), site_(site) {}

QFuture<ProblemListPage> LeetCodeProvider::fetchProblems(const ProblemQuery& q) {
  const QJsonObject variables{
      {"categorySlug", QString()},
      {"skip", q.offset},
      {"limit", q.limit},
      // 筛选在客户端 ProblemFilterModel 完成（关键词/难度/标签），服务端 filters 恒为空。
      {"filters", QJsonObject()},
  };
  auto body = graphqlBody(kOpProblemList, kListQuery, variables);
  // 审计 H5：列表拉取走指数退避重试（2s/4s/8s，仅传输类失败重试）
  auto future = client_->postJsonRetry(graphqlEndpoint(site_), body, /*maxRetries=*/3);
  return future.then([q](const HttpResponse& r) {
    return parseProblemList(
        parseData(r, kOpProblemList, QStringLiteral("skip=%1").arg(q.offset)));
  });
}

QFuture<ProblemListFetchResult> LeetCodeProvider::fetchAllProblems() {
  return startFetchAll(0);
}

QFuture<ProblemListFetchResult> LeetCodeProvider::fetchProblemsFrom(int skip) {
  // V1.9 增量拉取：从 skip 起分页拉满（新增题补拉），完整逻辑与全量一致
  return startFetchAll(qMax(0, skip));
}

QFuture<ProblemListFetchResult> LeetCodeProvider::startFetchAll(int skip) {
  auto state = std::make_shared<FetchAllState>();
  state->provider = this;
  state->all.reserve(5000);
  state->nextSkip = skip;
  state->progressCb = listProgressCb_;  // M8：拷贝进度回调供波次链使用
  auto promise = std::make_shared<QPromise<ProblemListFetchResult>>();
  QFuture<ProblemListFetchResult> result = promise->future();
  fetchAllWave(state, promise);
  return result;
}

QFuture<ProblemStatusPage> LeetCodeProvider::fetchAllProblemStatus() {
  // V1.9 快路径：/api/problems/all/ 单请求拿全量状态 + slug/标题（登录后 status 为
  // ac/notac/null；匿名恒空——上层对"全空且本地已有 ✅"做保护，不清缓存状态）。
  auto future = client_->getRetry(allProblemsEndpoint(site_), /*maxRetries=*/2);
  return future.then([](const HttpResponse& r) {
    if (r.errorCode != err::Code::Ok) {
      LOG_WARN("lc status refresh failed: {} (http {})", r.error.toStdString(), r.httpStatus);
      return ProblemStatusPage{};  // ok=false
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(r.body, &pe);
    if (pe.error != QJsonParseError::NoError) {
      LOG_WARN("lc status refresh invalid json: {}", pe.errorString().toStdString());
      return ProblemStatusPage{};
    }
    ProblemStatusPage page = parseStatusPage(doc);
    LOG_INFO("lc status refresh: items={} total={}", page.items.size(), page.totalNum);
    return page;
  });
}

namespace {

constexpr int kSummaryConcurrency = 4;

struct SummaryFetchState {
  alg::INetworkClient* client = nullptr;
  Site site = Site::Cn;
  QVector<QString> slugs;
  int next = 0;
  ProblemSummaryResult out;
};

void fetchSummaryWave(const std::shared_ptr<SummaryFetchState>& s,
                      const std::shared_ptr<QPromise<ProblemSummaryResult>>& promise);

void fetchSummaryWave(const std::shared_ptr<SummaryFetchState>& s,
                      const std::shared_ptr<QPromise<ProblemSummaryResult>>& promise) {
  QVector<QString> batch;
  batch.reserve(kSummaryConcurrency);
  while (s->next < s->slugs.size() && batch.size() < kSummaryConcurrency) {
    batch << s->slugs.at(s->next);
    ++s->next;
  }
  if (batch.isEmpty()) {
    promise->addResult(s->out);
    promise->finish();
    return;
  }
  QList<QFuture<Problem>> futures;
  futures.reserve(batch.size());
  for (const QString& slug : batch) {
    auto body = graphqlBody(kOpQuestionTitle, kTitleQuery, QJsonObject{{"titleSlug", slug}});
    futures << s->client->postJsonRetry(graphqlEndpoint(s->site), body, /*maxRetries=*/2)
                 .then([s, slug](const HttpResponse& r) {
                   const Problem p = parseQuestionSummary(parseData(r, kOpQuestionTitle, slug));
                   if (!p.isValid()) {
                     s->out.failedSlugs.push_back(slug);
                     s->out.retryableFailure =
                         s->out.retryableFailure || r.errorCode == err::Code::Network ||
                         r.httpStatus >= 500;
                   }
                   return p;
                 });
  }
  QtFuture::whenAll(futures.begin(), futures.end())
      .then([s, promise](const QList<QFuture<Problem>>& done) {
        for (const QFuture<Problem>& f : done) {
          const Problem p = f.result();
          if (p.isValid()) s->out.problems.push_back(p);
        }
        fetchSummaryWave(s, promise);
      });
}

}  // namespace

QFuture<ProblemSummaryResult> LeetCodeProvider::fetchProblemSummaries(
    const QVector<QString>& slugs) {
  auto promise = std::make_shared<QPromise<ProblemSummaryResult>>();
  QFuture<ProblemSummaryResult> result = promise->future();
  if (slugs.isEmpty()) {
    promise->addResult({});
    promise->finish();
    return result;
  }
  auto state = std::make_shared<SummaryFetchState>();
  state->client = client_;
  state->site = site_;
  state->slugs = slugs;
  state->out.attempted = true;
  state->out.problems.reserve(slugs.size());
  fetchSummaryWave(state, promise);
  return result;
}

void LeetCodeProvider::setListProgressCallback(std::function<void(int, int)> cb) {
  listProgressCb_ = std::move(cb);
}

QFuture<ProblemDetail> LeetCodeProvider::fetchProblemDetail(const QString& titleSlug) {
  auto body = graphqlBody(kOpQuestionData, kDetailQuery, QJsonObject{{"titleSlug", titleSlug}});
  // 审计 H5：详情拉取同样走退避重试
  auto future = client_->postJsonRetry(graphqlEndpoint(site_), body, /*maxRetries=*/3);
  return future.then([titleSlug](const HttpResponse& r) {
    return parseQuestionDetail(parseData(r, kOpQuestionData, titleSlug));
  });
}

QFuture<SubmitResponse> LeetCodeProvider::submit(const Submission& s) {
  const QJsonObject body{
      {"lang", "cpp"},
      {"question_id", s.questionId},
      {"typed_code", s.code},
  };
  auto future = client_->postJson(submitEndpoint(site_, s.titleSlug), QJsonDocument(body));
  return future.then([](const HttpResponse& r) {
    // 审计 M4：透传错误分类（网络/HTTP 状态）供 SubmissionService 分级提示；
    // 提交为写操作，不做自动重试（避免重复提交）。
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(r.body, &pe);
    if (pe.error != QJsonParseError::NoError) {
      SubmitResponse resp;
      resp.ok = false;
      resp.errorCode = static_cast<int>(r.errorCode);
      resp.httpStatus = r.httpStatus;
      return resp;
    }
    SubmitResponse resp = parseSubmitResponse(doc.object());
    if (!resp.ok) {
      resp.errorCode = static_cast<int>(r.errorCode);
      resp.httpStatus = r.httpStatus;
    }
    return resp;
  });
}

QFuture<JudgeResult> LeetCodeProvider::pollSubmission(const QString& submissionId) {
  auto future = client_->get(checkEndpoint(site_, submissionId));
  return future.then([](const HttpResponse& r) {
    // 审计 M3：check 请求网络失败标记 networkError（断网 ≠ 判题排队）
    if (r.errorCode != err::Code::Ok) {
      JudgeResult j;
      j.networkError = true;
      return j;
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(r.body, &pe);
    if (pe.error != QJsonParseError::NoError) return JudgeResult{};
    return parseJudgeResult(doc.object());
  });
}

QFuture<Session> LeetCodeProvider::validateSession() {
  auto body = graphqlBody(kOpUserStatus, kUserStatusQuery, {});
  auto future = client_->postJson(graphqlEndpoint(site_), body);
  return future.then([](const HttpResponse& r) {
    const UserStatusDto dto = parseUserStatus(parseData(r, kOpUserStatus));
    Session s;
    s.username = dto.displayName();
    s.valid = dto.isSignedIn;
    s.errorCode = static_cast<int>(r.errorCode);
    return s;
  });
}

}  // namespace alg::lc
