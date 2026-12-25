#pragma once

#include "composi/ui/state_flag.hpp"

#include "composi/composition/chain.hpp"

#include <any>
#include <concepts>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

/// Drag and drop. The C++ type of the value connects a source and a target:
///   mail_row(mail) | Draggable{MailId{mail.id}};
///   folder_row(folder) | DropTarget<MailId>{[=](MailId id) { move(id, folder); }, over};
/// To follow the pointer in your own control, such as a slider, use OnDrag.
namespace composi::ui {

/// Files and folders, for example from the Finder. Each path is absolute.
struct Files {
    std::vector<std::filesystem::path> paths;
    bool operator==(Files const &) const = default;
};

/// The user can drag the element, and the pointer then carries `value` and a picture of the element. A click on the element still works.
/// Files and std::string also go to other apps. A value of another type stays in this app.
struct Draggable {
    std::any value;

    template <class T>
        requires(std::copy_constructible<std::decay_t<T>> && !std::same_as<std::decay_t<T>, Draggable>)
    explicit Draggable(T &&v)
        : value(std::forward<T>(v)) {}
    explicit Draggable(char const *text)
        : value(std::string(text)) {}
};
Chain operator|(Chain chain,
                Draggable draggable);

/// Runs `action` when the user drops a value of the type T on the element. Files and std::string also come from other apps.
/// `over` is true while such a value is on the element, so that the content can show it:
///   State over{false};
///   box() | Background{[=] { Fill(Rectangle{}, *over ? blue : gray); }} | DropTarget<Files>{[=](Files files) { ... }, over};
/// `over` can also be one State for many elements, as for Hovered: `DropTarget<MailId>{action, {target, folder}}`.
/// If a target is inside another one, the inner one wins if it has the correct type. A text input inside the element keeps a text.
template <class T>
struct DropTarget {
    std::function<void(T)> action;
    std::optional<StateFlag> over = {};
};

namespace detail {
/// `type` is the only one that `action` gets.
Chain drop_target(Chain chain,
                  std::type_info const &type,
                  std::function<void(std::any const &)> action,
                  std::function<void(bool)> over);
} // namespace detail

template <class T>
Chain operator|(Chain chain,
                DropTarget<T> target) {
    auto const drop = [action = std::move(target.action)](std::any const &value) {
        action(std::any_cast<T const &>(value));
    };
    return detail::drop_target(
       std::move(chain),
       typeid(T),
       drop,
       target.over ? target.over->write : nullptr);
}

} // namespace composi::ui
