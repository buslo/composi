#pragma once

#include "composi/composition/chain.hpp"
#include "composi/reactive/state.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <source_location>
#include <string>
#include <vector>

namespace composi::ui {

/// What a toast tells.
enum class ToastRole {
    Normal,
    Error
};

/// The button of a toast. A click also closes the toast.
struct ToastAction {
    std::string label = {};
    std::function<void()> run = {};
};

/// A short message about something that happened.
struct Toast {
    std::string text;
    ToastAction action = {}; // without a function, there is no button
    ToastRole role = ToastRole::Normal;

    /// The time until it closes, or kInfinity to keep it. Without a value it is 5 seconds, and an error with an action stays.
    std::optional<double> seconds = {};

    /// A new toast replaces the open one with the same key. Use it if only the last one is still true:
    ///   toasts.show({.text = "Archived", .action = {"Undo", [=] { history.undo(); }}, .key = "archive"});
    std::string key = {};
};

/// The open toasts of a window. Keep it in the model, and connect it to the window with ShowToasts:
///   Window({...}, [=] { mail_screen(box) | ShowToasts{toasts}; });
///   toasts.show({.text = "Archived"});
/// It is a State, so the same rules apply: a component keeps it, a copy shares it, and an event handler writes it.
/// It keeps three toasts. One more closes the oldest one, but an error that waits for the user is the last to go.
class Toasts {
public:
    /// An open toast, with a number for its place in the tree.
    struct Item {
        std::size_t id = 0;
        Toast toast;
    };
    using Items = std::vector<std::shared_ptr<Item const>>; // the newest one is at the end

    explicit Toasts(std::source_location site = std::source_location::current())
        : items_(
             Items{},
             site) {}

    void show(Toast toast) const;
    void close(std::size_t id) const; // does nothing if the toast is closed already

    /// Subscribes, as `*` on a State does.
    Items items() const {
        return *items_;
    }

private:
    State<Items> items_;
};

/// Shows the toasts at the bottom of the element, in front of it. No toast closes while the pointer is on one of them.
/// VoiceOver and Narrator read each new one. An open Sheet or Alert is in front of them.
struct ShowToasts {
    Toasts toasts;
};
Chain operator|(Chain chain,
                ShowToasts show);

} // namespace composi::ui
