#pragma once

#include <functional>
#include <string>
#include <vector>

namespace composi::ui {

/// A button of a Notification.
struct NotificationButton {
    std::string label;
    std::function<void()> action = {};
};

/// A message in the corner of the screen, which stays in the notification center of the system. For a message in a window, use Toasts.
struct Notification {
    std::string title;
    std::string text = {};

    /// Runs after a click on the message. macOS and Windows do not open a window of the app themselves.
    /// The functions work until the app quits. A later click only starts the app on macOS, and Windows removes the message.
    std::function<void()> on_click = {};

    /// A link of this app, for OnOpenLink: "heron://mail/7". A click then opens the link and not on_click, also after the app quits.
    /// On Windows, the scheme must be in the LINKS of composi_add_app().
    std::string link = {};
    std::vector<NotificationButton> buttons = {};

    /// A new notification replaces the one with the same key, and close_notification() needs it.
    std::string key = {};
    bool sound = true;
};

/// Shows a notification. Call it on the UI thread:
///   show_notification({.title = mail.from, .text = mail.subject, .link = "heron://mail/7", .key = "mail-7"});
/// macOS asks the user for the permission at the first one. Without it, nothing is visible.
/// The program needs the name and the ID of composi_add_app() in CMake. Without them, this function only writes a line to the log.
void show_notification(Notification notification);

/// Removes a notification, for example because the user read the message in the app.
void close_notification(std::string const &key);

} // namespace composi::ui
