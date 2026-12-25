#pragma once

#include "composi/ui/control_style.hpp"

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <functional>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

/// Screens on top of each other, with a way back. The app owns the path to the visible screen, and the path is only data:
///   struct Inbox { bool operator==(Inbox const &) const = default; };
///   struct Thread { int id; bool operator==(Thread const &) const = default; };
///   using Route = std::variant<Inbox, Thread>;
///
///   NavigationPath<Route> path{Inbox{}};
///   NavigationStack(path, {
///       [=](Inbox) { inbox(path); },                          // a click there runs path.push(Thread{42})
///       [=](Thread const &route) { thread(route.id, path); },
///   });
namespace composi::ui {

namespace detail {

/// A number that no other screen has.
std::size_t next_screen_id();

struct AnyScreen {
    std::size_t id;
    NodeBuilder content;
};

/// `screens` returns the open screens. The last one is visible.
Chain navigation_stack(std::function<std::vector<AnyScreen>()> screens, std::function<void()> back);

template <class... F>
struct Overloaded : F... {
    using F::operator()...;
};

} // namespace detail

/// The open screens of a NavigationStack, from the first one to the visible one. It always has the first one.
/// It is a State, so the same rules apply: a component keeps it, a copy shares it, and an event handler writes it.
template <std::equality_comparable Route>
class NavigationPath {
public:
    /// One open screen. A route can be in the path two times, so each one has its own number.
    struct Entry {
        Route route;
        std::size_t id = detail::next_screen_id();
        bool operator==(Entry const &other) const { return id == other.id; }
    };

    explicit NavigationPath(Route first, std::source_location site = std::source_location::current()) : entries_(std::vector{Entry{std::move(first)}}, site) {}

    /// Opens a screen on top of the visible one.
    void push(Route route) const {
        auto next = entries_.peek();
        next.push_back({std::move(route)});
        entries_ = std::move(next);
    }

    /// Goes back to the screen before. On the first screen, it does nothing.
    void pop() const {
        auto next = entries_.peek();
        if (next.size() > 1) {
            next.pop_back();
            entries_ = std::move(next);
        }
    }

    /// Goes back to the first screen.
    void clear() const {
        auto next = entries_.peek();
        next.erase(next.begin() + 1, next.end());
        entries_ = std::move(next);
    }

    /// Replaces the whole path, for example for a link into the app: `path.set({Inbox{}, Thread{42}})`.
    /// The screens at the start that are the same keep their State. An empty path does nothing.
    void set(std::vector<Route> routes) const {
        if (routes.empty()) {
            return;
        }
        auto next = entries_.peek();
        std::size_t same = 0;
        while (same < std::min(next.size(), routes.size()) && next[same].route == routes[same]) {
            ++same;
        }
        next.erase(next.begin() + static_cast<std::ptrdiff_t>(same), next.end());
        for (std::size_t i = same; i < routes.size(); ++i) {
            next.push_back({std::move(routes[i])});
        }
        entries_ = std::move(next);
    }

    /// The route of the visible screen, and all the routes. Both subscribe, as `*` on a State does.
    Route current() const { return (*entries_).back().route; }
    std::vector<Route> routes() const {
        std::vector<Route> all;
        for (Entry &entry : entries()) {
            all.push_back(std::move(entry.route));
        }
        return all;
    }

    std::vector<Entry> entries() const { return *entries_; }

private:
    State<std::vector<Entry>> entries_;
};

/// One function for each type of route. It draws the screen of that route.
template <class Route>
class NavigationScreens;

template <class... Routes>
class NavigationScreens<std::variant<Routes...>> {
public:
    template <class... F>
        requires(sizeof...(F) > 0 && (!std::same_as<std::decay_t<F>, NavigationScreens> && ...))
    NavigationScreens(F... screens) {
        static_assert((std::invocable<detail::Overloaded<F...> const &, Routes const &> && ...), "a NavigationStack needs a function for each type of its route");
        draw_ = [all = detail::Overloaded<F...>{std::move(screens)...}](std::variant<Routes...> const &route) {
            std::visit([&](auto const &one) { all(one); }, route);
        };
    }

    void operator()(std::variant<Routes...> const &route) const { draw_(route); }

private:
    std::function<void(std::variant<Routes...> const &)> draw_;
};

/// Shows the last screen of `path`. The ones below it are KeptAlive, so a way back finds their State, scroll position, and focus.
/// It takes all the space that the parent offers. The keys to go back are cmd-[ on macOS, and Alt+Left on Windows.
template <class Route>
Chain NavigationStack(NavigationPath<Route> path, std::type_identity_t<NavigationScreens<Route>> screens) {
    auto const open = [=] {
        std::vector<detail::AnyScreen> all;
        for (auto const &entry : path.entries()) {
            all.push_back({entry.id, [screens, route = entry.route] { screens(route); }});
        }
        return all;
    };
    return detail::navigation_stack(open, [=] { path.pop(); });
}

/// The title in the bar of the screen around it: `Column(...) | NavigationTitle{"Inbox"}`. It does nothing outside of a NavigationStack.
struct NavigationTitle {
    std::string title;
};

/// Controls at the end of the bar: `Column(...) | NavigationActions{[=] { Button("New", write); }}`.
/// They have the theme of the bar, and not the one of the element.
struct NavigationActions {
    NodeBuilder content;
};

Chain operator|(Chain chain, NavigationTitle title);
Chain operator|(Chain chain, NavigationActions actions);

/// The motion of the screen around it, in place of the one of the NavigationStyle: `Form(...) | NavigationTransition::SlideUp`.
/// It moves the whole screen with its bar, and the screen below it, on a push and on a pop. It does not move the element itself.
Chain operator|(Chain chain, NavigationTransition transition);

} // namespace composi::ui
