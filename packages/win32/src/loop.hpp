#pragma once

#include <functional>

/// Work for later on the UI thread. It uses the messages of a hidden window, so it also runs while a dialog, a drag, or a
/// resize of the user has its own loop.
namespace composi::ui {

/// Makes the hidden window. Call it once on the UI thread, before the others.
void start_loop_messages();

/// Runs `task` in the next turn of the loop. Another thread can call it.
void run_later(std::function<void()> task);

/// Runs `task` after a time. Only the UI thread can call it.
void run_after(double seconds,
               std::function<void()> task);

} // namespace composi::ui
