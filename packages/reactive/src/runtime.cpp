#include "runtime.hpp"

#include "composi/reactive/scope.hpp"

#include <algorithm>
#include <cassert>
#include <functional>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace composi {
namespace detail {

Runtime &runtime() {
    static Runtime &instance = *new Runtime;
    return instance;
}

void check_thread() {
#ifndef NDEBUG
    static std::thread::id const ui_thread = std::this_thread::get_id();
    assert(ui_thread == std::this_thread::get_id() && "composi: only the UI thread can write a State or run a Scope. Use post()");
#endif
}

void wake_driver(bool was_idle) {
    if (!was_idle || runtime().draining) {
        return;
    }
    std::function<void()> wake;
    {
        std::lock_guard lock(runtime().mutex);
        wake = runtime().listener;
    }
    if (wake) {
        wake();
    }
}

void enqueue(Scope *scope) {
    if (!scope->try_mark_queued()) {
        return;
    }
    bool const was_idle = runtime().idle();
    runtime().dirty.push_back(scope);
    wake_driver(was_idle);
}

void remove_from_all_queues(Scope *scope) {
    std::erase(runtime().dirty, scope);
    // A null keeps the positions, because the topological order holds indices into the batch.
    for (std::vector<Scope *> *batch : runtime().active_batches) {
        std::ranges::replace(
           *batch,
           scope,
           nullptr);
    }
}

ActiveBatch::ActiveBatch()
    : scopes(std::exchange(runtime().dirty, {})) {
    runtime().active_batches.push_back(&scopes);
}
ActiveBatch::~ActiveBatch() {
    runtime().active_batches.pop_back();
}

} // namespace detail

void post(std::function<void()> task) {
    detail::Runtime &runtime = detail::runtime();
    std::function<void()> wake;
    {
        std::lock_guard lock(runtime.mutex);
        if (runtime.posted.empty()) {
            wake = runtime.listener;
        }
        runtime.posted.push_back(std::move(task));
    }
    if (wake) {
        wake();
    }
}

void set_recompose_listener(std::function<void()> on_dirty) {
    std::lock_guard lock(detail::runtime().mutex);
    detail::runtime().listener = std::move(on_dirty);
}

} // namespace composi
