#include "composi/reactive/drain.hpp"

#include "runtime.hpp"

#include "composi/reactive/scope.hpp"
#include "composi/reactive/staging.hpp"
#include "composi/reactive/topo_sort.hpp"

#include <algorithm>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

namespace composi {
namespace {

using detail::ActiveBatch;
using detail::runtime;

bool has_work() {
    if (!runtime().idle()) {
        return true;
    }
    std::lock_guard lock(runtime().mutex);
    return !runtime().posted.empty();
}

/// Runs the functions from post(), outside the lock, because a function can call post().
void run_posted() {
    std::vector<std::function<void()>> tasks;
    {
        std::lock_guard lock(runtime().mutex);
        tasks = std::exchange(runtime().posted, {});
    }
    for (std::function<void()> const &task : tasks) {
        task();
    }
}

void run_in_queue_order(ActiveBatch &batch) {
    for (Scope *&entry : batch.scopes) {
        if (Scope *scope = entry) { // null: an earlier scope of this batch destroyed it
            scope->clear_queued();
            scope->run();
        }
    }
}

/// Returns the batch indices with each producer before its consumers.
std::vector<int> producers_first(std::vector<Scope *> const &scopes) {
    int const count = static_cast<int>(scopes.size());
    std::unordered_map<Scope *, int> index;
    index.reserve(scopes.size());
    for (int i = 0; i < count; ++i) {
        index.emplace(scopes[i], i);
    }

    std::vector<std::pair<int, int>> edges;
    for (int consumer = 0; consumer < count; ++consumer) {
        for (Scope *producer : scopes[consumer]->producers()) {
            if (auto const it = index.find(producer); it != index.end()) {
                edges.emplace_back(it->second, consumer);
            }
        }
    }

    TopoResult result = topo_sort(count, edges);
    if (result.has_cycle) {
        throw std::runtime_error("composi: reactive dependency cycle (a derived/sink chain depends on itself)");
    }
    return std::move(result.order);
}

void run_producers_first(ActiveBatch &batch) {
    for (int const i : producers_first(batch.scopes)) {
        if (Scope *scope = batch.scopes[i]) {   // null: an earlier scope of this batch destroyed it
            std::erase(runtime().dirty, scope); // a producer in this batch can queue it again
            scope->clear_queued();
            scope->run();
        }
    }
}

void run_until_idle() {
    for (int pass = 1; has_work(); ++pass) {
        if (pass > detail::kMaxPasses) {
            throw std::runtime_error("composi: maximum update depth exceeded (recompose did not converge after 100 passes)");
        }
        run_posted();
        commit_staged();
        ActiveBatch batch;
        if (runtime().policy == DrainPolicy::Topological) {
            run_producers_first(batch);
        } else {
            run_in_queue_order(batch);
        }
    }
}

} // namespace

void set_drain_policy(DrainPolicy policy) {
    runtime().policy = policy;
}

void drain() {
    detail::check_thread();
    struct Draining {
        bool previous = std::exchange(runtime().draining, true);
        ~Draining() {
            runtime().draining = previous;
        }
    } draining;
    run_until_idle();
}

void recompose() {
    drain();
}

} // namespace composi
