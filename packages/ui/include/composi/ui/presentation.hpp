#pragma once

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/reactive/state.hpp"

#include <functional>
#include <string>
#include <vector>

/// Content in front of everything else in a window, but not outside of it. Each one is a modifier with a State that says if it is open:
///   State open{false};
///   Button("Info", [=] { open = true; }) | Popover{open, [] { Text("...") | Padding{16}; }};
/// The content exists only while it is open, so it starts with a new State each time. It has the theme and the Font of the element.
/// It is as large as its content, up to the size of the window. Its first input gets the focus, and Tab stays inside it.
/// After it closes, the focus goes back.
namespace composi::ui {

/// A panel below the element, or above it if there is more space. A click outside of it and Escape write false to `open`.
struct Popover {
    State<bool> open;
    NodeBuilder content;
};

/// A dialog in the center that blocks the window until the app writes false to `open`. Give it a button that closes it:
///   Button("Cancel", [=] { open = false; }) | Shortcut{.key = kEscapeKey, .command = false};
struct Sheet {
    State<bool> open;
    NodeBuilder content;
};

/// What a button of an Alert does.
enum class AlertRole {
    Normal,
    Cancel, // Escape clicks it
    Destructive
};

/// One button of an Alert.
struct AlertButton {
    std::string label;
    std::function<void()> action = {};
    AlertRole role = AlertRole::Normal;
};

/// A dialog for a message or a question. Each button closes it, writes false to `open`, and then runs its action:
///   ... | Alert{.open = ask, .title = "Delete the file?", .buttons = {{"Delete", remove, AlertRole::Destructive}, {"Cancel", {}, AlertRole::Cancel}}}
/// The first button is on the right. Return clicks it, but only with AlertRole::Normal. Without buttons, there is one that says OK.
struct Alert {
    State<bool> open;
    std::string title;
    std::string message = {};
    std::vector<AlertButton> buttons = {};
};

Chain operator|(Chain chain,
                Popover popover);
Chain operator|(Chain chain,
                Sheet sheet);
Chain operator|(Chain chain,
                Alert alert);

} // namespace composi::ui
