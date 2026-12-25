#pragma once

#include "composi/reactive/drain.hpp"

#include <functional>
#include <mutex>
#include <vector>

/// The internal state that the source files of this package share. See docs/reactive.md.
namespace composi {

class CellBase;
class Scope;

namespace detail {

/// A drain that does not settle in this many passes throws.
inline constexpr int kMaxPasses = 100;

/// All members belong to the UI thread, except those that `mutex` guards.
struct Runtime {
    Scope *current = nullptr; // the scope that runs now
    std::vector<Scope *> dirty;
    std::vector<CellBase *> staged;
    std::vector<std::vector<Scope *> *> active_batches; // more than one if a scope body calls drain()
    DrainPolicy policy = DrainPolicy::Cascade;
    bool draining = false;

    std::mutex mutex;
    std::vector<std::function<void()>> posted;
    std::function<void()> listener;

    bool idle() const {
        return dirty.empty() && staged.empty();
    }
};

/// The one runtime. It is never destroyed, so a static State or Scope can die at any time.
Runtime &runtime();

/// Debug builds assert that one thread does all the work. The first thread that calls this is the UI thread.
void check_thread();

/// Tells the driver that work arrived on an idle runtime.
void wake_driver(bool was_idle);

/// Queues a scope, unless it is already queued.
void enqueue(Scope *scope);

/// Removes a dying scope from the queue and from each active batch.
void remove_from_all_queues(Scope *scope);

/// Takes the dirty queue. If a scope dies during the batch, its entry becomes null.
class ActiveBatch {
public:
    ActiveBatch();
    ~ActiveBatch();
    ActiveBatch(ActiveBatch const &) = delete;
    ActiveBatch &operator=(ActiveBatch const &) = delete;

    std::vector<Scope *> scopes;
};

} // namespace detail
} // namespace composi
