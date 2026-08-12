#pragma once

#include <QFuture>

#include <QtConcurrent/QtConcurrent>

#include <functional>
#include <type_traits>
#include <utility>

namespace alg {

// 后台任务调度（TDD 6.12.2 infra/task_executor）：QThreadPool 封装。
// 仅头文件实现；CompilerService / RunnerEngine 用它把阻塞任务放到后台线程。
class TaskExecutor {
 public:
  template <typename Fn>
  auto run(Fn&& fn) -> QFuture<std::invoke_result_t<Fn>> {
    return QtConcurrent::run(std::forward<Fn>(fn));
  }
};

}  // namespace alg
