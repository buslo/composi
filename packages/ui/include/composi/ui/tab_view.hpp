#pragma once

#include "composi/ui/control_style.hpp"
#include "composi/ui/text_or_content.hpp"

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/reactive/state.hpp"

#include <concepts>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace composi::ui {

/// One tab of a TabView, with its page.
template <class T>
struct TabPage {
    T value;             // each tab needs another one
    TextOrContent label; // your own content can have a number next to the text
    std::string icon;    // the same as for an Image, or empty
    NodeBuilder content;
};

namespace detail {

struct AnyTabPage {
    std::size_t key;
    TextOrContent label;
    std::string icon;
    NodeBuilder content;
};

/// `selected` returns the index of the visible page, or nothing if no page has the value of the State.
Chain tab_view(std::vector<AnyTabPage> pages,
               std::function<std::optional<std::size_t>()> selected,
               std::function<void(std::size_t)> select);

} // namespace detail

/// Pages with a bar of tabs that selects one of them:
///   State page{Page::Mail};
///   TabView(page, {
///       {Page::Mail, "Mail", "icons/mail.svg", [=] { mail(); }},
///       {Page::Settings, "Settings", "icons/settings.svg", [=] { settings(); }},
///   });
/// A page starts when it is visible for the first time. After that it is KeptAlive, so it keeps its State and its scroll position.
/// It takes all the space that the parent offers. A TabViewStyle changes the bar and its place.
template <std::equality_comparable T>
Chain TabView(State<T> value,
              std::type_identity_t<std::vector<TabPage<T>>> pages) {
    std::vector<detail::AnyTabPage> all;
    std::vector<T> values;
    for (TabPage<T> &page : pages) {
        all.push_back({
            std::hash<T>{}(page.value),
            std::move(page.label),
            std::move(page.icon),
            std::move(page.content),
        });
        values.push_back(std::move(page.value));
    }
    auto const selected = [=]() -> std::optional<std::size_t> {
        T const current = *value;
        for (std::size_t i = 0; i < values.size(); ++i) {
            if (values[i] == current) {
                return i;
            }
        }
        return std::nullopt;
    };
    return detail::tab_view(
       std::move(all),
       selected,
       [=](std::size_t index) {
           value = values[index];
       });
}

} // namespace composi::ui
