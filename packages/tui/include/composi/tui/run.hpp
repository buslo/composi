#pragma once

#include "composi/composition/node_builder.hpp"

#include <chrono>
#include <functional>

namespace composi::tui {

/// Shows `content` in the terminal until the user presses Esc or Ctrl-C. Returns the exit code of the process.
int run(NodeBuilder content);

/// Calls `tick` on the UI thread at each interval. Returns a function that stops the timer, for use as an effect cleanup.
std::function<void()> every(std::chrono::milliseconds interval,
                            std::function<void()> tick);

} // namespace composi::tui
