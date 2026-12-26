#pragma once

#include "composi/composition/chain.hpp"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// What another app asks this app to open. The program needs composi_add_app() with LINKS or FILES.
namespace composi::ui {

/// The address of a link, in its parts. For heron://mail/7?reply=yes, part(0) is "mail", number(1) is 7, and query("reply") is "yes".
/// It accepts each text, and a part that is not there is empty.
class Url {
public:
    explicit Url(std::string text);

    std::string const &text() const {
        return text_;
    }

    /// The text before the first ":", in lowercase.
    std::string const &scheme() const {
        return scheme_;
    }

    /// The texts between the "/", from the one after "://". It has no empty ones.
    std::vector<std::string> const &parts() const {
        return parts_;
    }
    std::string part(std::size_t index) const;

    /// The part as a number, or nothing if it has other characters or is too large.
    std::optional<int> number(std::size_t index) const;

    /// The value after "name=", or nothing.
    std::optional<std::string> query(std::string_view name) const;

    bool operator==(Url const &other) const {
        return text_ == other.text_;
    }

private:
    std::string text_;
    std::string scheme_;
    std::vector<std::string> parts_;
    std::string query_;
};

/// Runs `action` after a click on a link of this app, also if the click starts the app. Declare it next to the windows, in the content of run():
///   OnOpenLink([=](Url const &url) { if (auto const id = url.number(1)) { show(*id); } });
/// Each web page can open a link, so it must only show something. Ask the user before it changes, sends, or deletes data.
/// It does not open a window itself. With more than one OnOpenLink, the last one gets the link. Without one, the link waits for it.
Chain OnOpenLink(std::function<void(Url const &)> action);

/// The same for files that the user opens with this app. On macOS, all files of one action come together. On Windows, each one comes alone.
Chain OnOpenFiles(std::function<void(std::vector<std::filesystem::path> const &)> action);

/// Runs `action` when the user starts the app again while it runs, for example with a click in the Dock.
/// An app with a SystemTray needs it to open its window. Without it, the open window comes to the front.
Chain OnReopen(std::function<void()> action);

} // namespace composi::ui
