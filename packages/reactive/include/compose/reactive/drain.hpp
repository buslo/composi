#pragma once

#include <functional>

namespace compose {

/// The order in which drain() runs the queued scopes.
enum class DrainPolicy {
    Cascade,     // the queue order, until no scope is queued
    Topological, // each producer before its consumers, so each scope runs once in a pass
};

/// Sets the policy. The default is Cascade.
void set_drain_policy(DrainPolicy policy);

/// Runs the posted functions, commits the staged writes, and runs the queued scopes, until no work is left.
/// Throws std::runtime_error on a dependency cycle, or after 100 passes.
void drain();

/// The same as drain(). A driver calls it once for each tick.
void recompose();

/// Gives `task` to the next drain(). This is the only function that another thread can call.
/// Use it to write a State from a timer or a network thread.
void post(std::function<void()> task);

/// Sets the function that tells the driver to call drain(). Pass {} to clear it.
/// post() calls it on the thread of the caller, so it must be safe on each thread that posts.
void set_recompose_listener(std::function<void()> on_dirty);

} // namespace compose
