#pragma once

#include "composi/ui/menu.hpp"

#include "composi/composition/chain.hpp"
#include "composi/reactive/state.hpp"

#include <functional>
#include <optional>
#include <string>

namespace composi::ui {

/// The placeholder and the keys of a SearchField.
struct SearchFieldOptions {
    std::string placeholder = "Search";
    std::function<void()> on_submit = {};             // runs on Enter
    std::optional<Shortcut> shortcut = Shortcut{"f"}; // gives the field the focus
};

/// An input for a search: `SearchField(text)`. Each change goes to `text` at once.
/// cmd-F gives it the focus. Escape and a button in it remove the text. A SearchFieldStyle changes the look.
Chain SearchField(State<std::string> text,
                  SearchFieldOptions options = {});

/// A SearchField in the bar of the screen around it: `mail_list() | Searchable{search}`. The NavigationStyle decides the place.
/// It does nothing outside of a NavigationStack.
struct Searchable {
    State<std::string> text;
    SearchFieldOptions options = {};
};
Chain operator|(Chain chain,
                Searchable searchable);

} // namespace composi::ui
