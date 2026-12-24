#pragma once

#include "compose/composition/node_builder.hpp"

#include <chrono>
#include <functional>

namespace term {

/// Shows `content` in the terminal until the user presses Esc or Ctrl-C. Returns the exit code of the process.
int run(compose::NodeBuilder content);

/// Calls `tick` on the UI thread at each interval. Returns a function that stops the timer, for use as an effect cleanup.
std::function<void()> every(std::chrono::milliseconds interval, std::function<void()> tick);

} // namespace term
