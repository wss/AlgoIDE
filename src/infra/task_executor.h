#pragma once

#include <QFuture>
#include <QFutureWatcher>

#include <QtConcurrent/QtConcurrent>

#include <functional>
#include <mutex>
#include <type_traits>
#include <utility>
#include <vector>

namespace alg {

// 后台任务调度（TDD 6.12.2 infra/task_executor）：QThreadPool 封装。
// 仅头文件实现；CompilerService / RunnerEngine 用它把阻塞任务放到后台线程。
// 审计 M13：追踪在途任务（类型擦除为 QFuture<void> + watcher），析构时等待
// （任务均为有界阻塞操作）并断开/销毁 watcher，避免退出期 worker 持有已析构
// 栈对象的 use-after-free。
class TaskExecutor {
 public:
  ~TaskExecutor() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (TrackedTask& task : tasks_) {
      if (!task.future.isFinished()) task.future.waitForFinished();  // 有界任务，等待其完成
      if (task.watcher) {
        QObject::disconnect(task.watcher, nullptr, nullptr, nullptr);
        delete task.watcher;
        task.watcher = nullptr;
      }
    }
    tasks_.clear();
  }

  template <typename Fn>
  auto run(Fn&& fn) -> QFuture<std::invoke_result_t<Fn>> {
    using Result = std::invoke_result_t<Fn>;
    QFuture<Result> future = QtConcurrent::run(std::forward<Fn>(fn));
    std::lock_guard<std::mutex> lock(mutex_);
    // 清理已完成任务（析构时只等待在途的）
    for (TrackedTask& task : tasks_) {
      if (task.future.isFinished() && task.watcher) {
        delete task.watcher;
        task.watcher = nullptr;
      }
    }
    tasks_.erase(std::remove_if(tasks_.begin(), tasks_.end(),
                                [](const TrackedTask& t) { return t.future.isFinished(); }),
                 tasks_.end());
    TrackedTask task;
    task.future = future;  // QFuture<Result> → QFuture<void> 隐式转换
    task.watcher = new QFutureWatcher<Result>();
    static_cast<QFutureWatcher<Result>*>(task.watcher)->setFuture(future);
    tasks_.push_back(std::move(task));
    return future;
  }

 private:
  struct TrackedTask {
    QFuture<void> future;
    QObject* watcher = nullptr;
  };

  std::mutex mutex_;
  std::vector<TrackedTask> tasks_;
};

}  // namespace alg
