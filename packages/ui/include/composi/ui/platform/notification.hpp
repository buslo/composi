#pragma once

#include "composi/ui/notification.hpp"

#include <cstddef>
#include <optional>
#include <string>

/// The native half of show_notification().
namespace composi::ui {

/// Gives a notification to the system. Its key is never empty.
void post_notification(Notification const &notification);

/// Takes it back.
void withdraw_notification(std::string const &key);

/// The platform calls it on the UI thread after a click on the message, or on the button with this index.
/// `link` is the one of the notification, because its functions are gone if it is from an earlier run of the app.
void notification_clicked(std::string const &key,
                          std::optional<std::size_t> button,
                          std::string const &link = "");

} // namespace composi::ui
