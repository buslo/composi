#include "composi/ui/platform/open.hpp"
#include "composi/ui/platform/platform.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/effect.hpp"
#include "composi/reactive/remember.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

/// Replaces each %41 with its character. Another "%" stays.
std::string decoded(std::string_view text) {
    std::string result;
    for (std::size_t i = 0; i < text.size(); ++i) {
        unsigned char code = 0;
        std::string_view const digits = text.substr(i + 1, 2);
        if (text[i] == '%' && digits.size() == 2 && std::from_chars(digits.data(), digits.data() + 2, code, 16).ptr == digits.data() + 2) {
            result += static_cast<char>(code);
            i += 2;
        } else {
            result += text[i];
        }
    }
    return result;
}

/// Calls `body` with each text between two `separator`.
template <class F>
void split(std::string_view text,
           char separator,
           F const &body) {
    while (!text.empty()) {
        std::size_t const end = std::min(text.find(separator), text.size());
        body(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
    }
}

/// The functions of the app for one kind of event, and the events that wait for one. On the one UI thread.
template <class Event>
class Listeners {
public:
    using Action = std::function<void(Event const &)>;

    static Listeners &get() {
        static Listeners all;
        return all;
    }

    /// Later, because an event can start the app, and its windows are not there yet.
    void add(Event event) {
        waiting_.push_back(std::move(event));
        run_later();
    }

    /// Declares `action` until the component goes away.
    void listen(Action action) {
        auto const latest = remember([] {
            return std::make_shared<Action>();
        });
        *latest = std::move(action);
        Effect(0, [=, this] {
            actions_.push_back(latest);
            run_later();
            return [=, this] {
                std::erase(actions_, latest);
            };
        });
    }

private:
    void run_later() {
        if (waiting_.empty()) {
            return;
        }
        run_after(0, [this] {
            if (actions_.empty()) {
                return;
            }
            Action const action = *actions_.back(); // a copy, because the action can replace the original
            for (Event const &event : std::exchange(waiting_, {})) {
                action(event);
            }
        });
    }

    std::vector<std::shared_ptr<Action>> actions_;
    std::vector<Event> waiting_;
};

using Files = std::vector<std::filesystem::path>;

std::vector<std::shared_ptr<std::function<void()>>> &reopen_actions() {
    static std::vector<std::shared_ptr<std::function<void()>>> all;
    return all;
}

/// The kinds of components in this file. A component with another number does not take over the state.
enum class Kind : std::size_t {
    Link = 1,
    Files,
    Reopen
};

Chain component(Kind kind,
                std::function<void()> body) {
    return Chain{std::make_shared<ComponentNode>(std::move(body), std::to_underlying(kind))};
}

} // namespace

Url::Url(std::string text)
    : text_(std::move(text)) {
    std::string_view rest = text_;
    rest = rest.substr(0, rest.find('#'));
    if (std::size_t const end = rest.find(':'); end != std::string_view::npos) {
        for (char const c : rest.substr(0, end)) {
            scheme_ += c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
        }
        rest.remove_prefix(end + 1);
    }
    if (std::size_t const start = rest.find('?'); start != std::string_view::npos) {
        query_ = rest.substr(start + 1);
        rest = rest.substr(0, start);
    }
    split(
       rest,
       '/',
       [this](std::string_view part) {
           if (!part.empty()) {
               parts_.push_back(decoded(part));
           }
       });
}

std::string Url::part(std::size_t index) const {
    return index < parts_.size() ? parts_[index] : "";
}

std::optional<int> Url::number(std::size_t index) const {
    std::string const text = part(index);
    int value = 0;
    auto const [end, error] = std::from_chars(
       text.data(),
       text.data() + text.size(),
       value);
    return error == std::errc() && end == text.data() + text.size() ? std::optional(value) : std::nullopt;
}

std::optional<std::string> Url::query(std::string_view name) const {
    std::optional<std::string> found;
    split(
       query_,
       '&',
       [&](std::string_view pair) {
           std::size_t const end = std::min(pair.find('='), pair.size());
           if (!found && decoded(pair.substr(0, end)) == name) {
               found = decoded(pair.substr(std::min(end + 1, pair.size())));
           }
       });
    return found;
}

Chain OnOpenLink(std::function<void(Url const &)> action) {
    return component(Kind::Link, [action = std::move(action)] {
        Listeners<Url>::get().listen(action);
    });
}

Chain OnOpenFiles(std::function<void(Files const &)> action) {
    return component(Kind::Files, [action = std::move(action)] {
        Listeners<Files>::get().listen(action);
    });
}

Chain OnReopen(std::function<void()> action) {
    return component(Kind::Reopen, [action = std::move(action)] {
        auto const latest = remember([] {
            return std::make_shared<std::function<void()>>();
        });
        *latest = action;
        Effect(0, [=] {
            reopen_actions().push_back(latest);
            return [=] {
                std::erase(reopen_actions(), latest);
            };
        });
    });
}

void open_link(std::string text) {
    Listeners<Url>::get().add(Url(std::move(text)));
}

void open_files(Files files) {
    if (!files.empty()) {
        Listeners<Files>::get().add(std::move(files));
    }
}

bool reopen() {
    if (reopen_actions().empty()) {
        return false;
    }
    run_after(0, [action = *reopen_actions().back()] {
        action();
    });
    return true;
}

} // namespace composi::ui
