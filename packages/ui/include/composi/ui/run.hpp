#pragma once

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/reactive/state.hpp"

#include <functional>
#include <optional>
#include <string>
#include <utility>

namespace composi::ui {

/// Where a Window keeps its last place and size. The text is only for the platform that wrote it.
struct WindowPlace {
    std::function<std::string()> read = {};
    std::function<void(std::string)> write = {};

    WindowPlace() = default;
    WindowPlace(State<std::string> state)
        : read([=] {
              return state.peek(); // a move of the window must not run the component again
          }),
          write([=](std::string text) {
              state = std::move(text);
          }) {}
};

/// The title, the size, and the close action of a Window.
struct WindowOptions {
    std::string title = {};

    /// The size of the content when the window opens. The user can change it. A new value here changes it again.
    double width = 480;
    double height = 320;

    /// The limits of that size, for the user and for `width` and `height`. A side without a value has no limit.
    /// A minimum wins over a smaller maximum.
    std::optional<double> min_width = {};
    std::optional<double> min_height = {};
    std::optional<double> max_width = {};
    std::optional<double> max_height = {};

    /// False hides the bar and the title, and the content starts at the top edge of the window.
    /// The close, minimize, and zoom buttons stay in the top left corner, or in the top right one on Windows, in front of the content.
    /// The user can still move the window by its top edge.
    bool title_bar = true;

    /// The window opens at its last place, with its last size. Give it a State of a SettingsStore:
    ///   .place = settings.state("window", "")
    /// `width` and `height` are then only for the first time.
    WindowPlace place = {};

    /// Runs when the user wants to close the window. The window stays open until the app no longer declares it:
    ///   if (*open) { Window({.on_close = [=] { open = false; }}, [] { ... }); }
    /// Without this function, the window closes immediately.
    std::function<void()> on_close = {};
};

/// Declares a window. It is open while the content of run() declares it. A window cannot be inside another window.
Chain Window(WindowOptions options,
             NodeBuilder content);

/// Runs an app. `content` declares the windows, and it can have its own State:
///   int main() { return run([] { Window({.title = "Counter"}, [] { counter(); }); }); }
/// Call it on the main thread. It returns the exit code of the process after the last window closes.
/// With a SystemTray, it returns only after quit(), or after the user quits the app.
int run(NodeBuilder content);

/// Ends run(), also while windows are open. The app still writes its settings.
void quit();

/// Shows the front window of the app in front of the other apps, also if it is minimized. A window that opens from a SystemTray does this itself.
void bring_to_front();

} // namespace composi::ui
