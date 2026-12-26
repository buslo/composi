// The functions of the notifications. The system knows only their keys.
#include "composi/ui/platform/notification.hpp"
#include "composi/ui/platform/open.hpp"

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

namespace composi::ui {
namespace {

/// The ones that the user can still click, on the one UI thread.
std::unordered_map<std::string, Notification> &open_ones() {
    static std::unordered_map<std::string, Notification> all;
    return all;
}

} // namespace

void show_notification(Notification notification) {
    static std::size_t count = 0;
    if (notification.key.empty()) {
        notification.key = "composi-" + std::to_string(++count);
    }
    auto const &kept = open_ones().insert_or_assign(
                                     std::string(notification.key),
                                     std::move(notification))
                          .first->second;
    post_notification(kept);
}

void close_notification(std::string const &key) {
    open_ones().erase(key);
    withdraw_notification(key);
}

void notification_clicked(std::string const &key,
                          std::optional<std::size_t> button,
                          std::string const &link) {
    auto const node = open_ones().extract(key); // the system removes it after a click
    if (!link.empty() && (!button || node.empty())) {
        open_link(link);
        return;
    }
    if (node.empty()) {
        return; // it is from an earlier run of the app
    }
    Notification const &clicked = node.mapped();
    std::function<void()> action = clicked.on_click;
    if (button) {
        action = *button < clicked.buttons.size() ? clicked.buttons[*button].action : nullptr;
    }
    if (action) {
        action();
    }
}

} // namespace composi::ui
