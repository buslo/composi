#pragma once

#include "composi/ui/control_style.hpp"
#include "composi/ui/style.hpp"
#include "composi/ui/text_or_content.hpp"
#include "composi/ui/window_metrics.hpp"

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <functional>
#include <optional>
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

/// The middle column of a NavigationSplitView with three columns.
struct NavigationListOptions {
    State<double> width;
    double min = 220; // the limits of the width
    double max = 420;

    /// The smallest tier of the window with three columns. A narrower window has two, and the middle one becomes the first screen of the stack.
    SizeTier split_from = SizeTier::Expanded;
};

/// The widths of a NavigationSplitView, and what it shows without a selection.
struct NavigationSplitViewOptions {
    /// The smallest tier of the window with both sides. In a narrower window, the view is a NavigationStack.
    /// It is the tier of the whole window, so use Expanded if the view has something next to it.
    SizeTier split_from = SizeTier::Medium;

    double min = 180; // the limits of the width of the sidebar
    double max = 320;
    double min_rest = 320; // the smallest width of the other side. It wins over `min`

    /// Hides the sidebar while the view has both sides. It keeps its State. A change moves the sidebar and the line over the left edge.
    bool hidden = false;

    /// With a value, a wide window has three columns: the first screen, the second one, and a stack with the others.
    std::optional<NavigationListOptions> list = {};

    NodeBuilder placeholder = {};        // what the column after the sidebar shows while only the first screen is open
    NodeBuilder detail_placeholder = {}; // what the third column shows while no screen is in it
    ColorStyle line = {0.5, 0.5, 0.5, 0.3};
};

namespace detail {

/// A number that no other screen has.
std::size_t next_screen_id();

struct AnyScreen {
    std::size_t id;
    NodeBuilder content;
};

/// `screens` returns the open screens. The last one is visible.
Chain navigation_stack(std::function<std::vector<AnyScreen>()> screens,
                       std::function<void()> back);
Chain navigation_split_view(std::function<std::vector<AnyScreen>()> screens,
                            std::function<void()> back,
                            State<double> width,
                            NavigationSplitViewOptions options);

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
        bool operator==(Entry const &other) const {
            return id == other.id;
        }
    };

    explicit NavigationPath(Route first,
                            std::source_location site = std::source_location::current())
        : entries_(
             std::vector{Entry{std::move(first)}},
             site) {}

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

    /// Opens a screen directly on top of the first one, in place of all the others. This is for a list in the first screen,
    /// such as the sidebar of a NavigationSplitView. If the screen is already there, it keeps its State.
    void select(Route route) const {
        set({entries_.peek().front().route, std::move(route)});
    }

    /// The same on top of the screen of `below`, for a list in the middle column: `path.select_on(NoteList{folder}, OpenNote{id})`.
    /// If `below` is not open, it opens too, on top of the first screen.
    void select_on(Route const &below,
                   Route route) const {
        std::vector<Route> next;
        for (Entry const &entry : entries_.peek()) {
            next.push_back(entry.route);
            if (entry.route == below) {
                break;
            }
        }
        if (next.back() != below) {
            next.erase(next.begin() + 1, next.end());
            next.push_back(below);
        }
        next.push_back(std::move(route));
        set(std::move(next));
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
    Route current() const {
        return (*entries_).back().route;
    }
    std::vector<Route> routes() const {
        std::vector<Route> all;
        for (Entry &entry : entries()) {
            all.push_back(std::move(entry.route));
        }
        return all;
    }

    std::vector<Entry> entries() const {
        return *entries_;
    }

    /// The whole path, for an UndoHistory.
    State<std::vector<Entry>> const &state() const {
        return entries_;
    }

private:
    State<std::vector<Entry>> entries_;
};

/// One function for each type of route. It draws the screen of that route.
template <class Route>
class NavigationScreens;

/// The screens for a variant of routes: one function for each type.
template <class... Routes>
class NavigationScreens<std::variant<Routes...>> {
public:
    template <class... F>
        requires(sizeof...(F) > 0 && (!std::same_as<std::decay_t<F>, NavigationScreens> && ...))
    NavigationScreens(F... screens) {
        static_assert(
           (std::invocable<detail::Overloaded<F...> const &, Routes const &> && ...),
           "a NavigationStack needs a function for each type of its route");
        draw_ = [all = detail::Overloaded<F...>{std::move(screens)...}](std::variant<Routes...> const &route) {
            std::visit(
               [&](auto const &one) {
                   all(one);
               },
               route);
        };
    }

    void operator()(std::variant<Routes...> const &route) const {
        draw_(route);
    }

private:
    std::function<void(std::variant<Routes...> const &)> draw_;
};

namespace detail {

template <class Route>
std::function<std::vector<AnyScreen>()> open_screens(NavigationPath<Route> path,
                                                     NavigationScreens<Route> screens) {
    return [=] {
        std::vector<AnyScreen> all;
        for (auto const &entry : path.entries()) {
            all.push_back({entry.id, [screens, route = entry.route] {
                               screens(route);
                           }});
        }
        return all;
    };
}

} // namespace detail

/// Shows the last screen of `path`. The ones below it are KeptAlive, so a way back finds their State, scroll position, and focus.
/// It takes all the space that the parent offers. The keys to go back are cmd-[ on macOS, and Alt+Left on Windows.
template <class Route>
Chain NavigationStack(NavigationPath<Route> path,
                      std::type_identity_t<NavigationScreens<Route>> screens) {
    return detail::navigation_stack(detail::open_screens(path, std::move(screens)), [=] {
        path.pop();
    });
}

/// The same path in two places: the first screen is a sidebar, and the other ones are a NavigationStack next to it.
///   State width{220.0};
///   NavigationSplitView(path, width, {.placeholder = [] { Text("No message") }}, {
///       [=](Inbox) { inbox(path); },                          // a click there runs path.select(Thread{42})
///       [=](Thread const &route) { thread(route.id, path); },
///   });
/// With `.list`, a window of SizeTier::Expanded has a third column between them, for the second screen:
///   NavigationSplitView(path, width, {.list = NavigationListOptions{.width = list_width}}, { ... });
/// In a window of SizeTier::Compact, it looks and works like one NavigationStack. Each screen keeps its State when that changes.
/// The user can drag the line, which writes `width`. A NavigationStyle and the modifiers of a screen work as in a NavigationStack.
template <class Route>
Chain NavigationSplitView(NavigationPath<Route> path,
                          State<double> width,
                          NavigationSplitViewOptions options,
                          std::type_identity_t<NavigationScreens<Route>> screens) {
    return detail::navigation_split_view(
       detail::open_screens(path, std::move(screens)),
       [=] {
           path.pop();
       },
       std::move(width),
       std::move(options));
}
template <class Route>
Chain NavigationSplitView(NavigationPath<Route> path,
                          State<double> width,
                          std::type_identity_t<NavigationScreens<Route>> screens) {
    return NavigationSplitView(
       std::move(path),
       std::move(width),
       {},
       std::move(screens));
}

/// The title in the bar of the screen around it: `Column(...) | NavigationTitle{"Inbox"}`. It does nothing outside of a NavigationStack.
/// It can be your own content, side by side: `NavigationTitle{[=] { Image(icon) | Frame{16, 16}; Text("Inbox"); }}`.
/// The back button of the next screen can show it too, so put a button into the NavigationActions and not here.
struct NavigationTitle {
    TextOrContent title;
};

/// Controls at the end of the bar: `Column(...) | NavigationActions{[=] { Button("New", write); }}`.
/// They have the theme of the bar, and not the one of the element.
struct NavigationActions {
    NodeBuilder content;
};

Chain operator|(Chain chain,
                NavigationTitle title);
Chain operator|(Chain chain,
                NavigationActions actions);

/// The motion of the screen around it, in place of the one of the NavigationStyle: `Form(...) | NavigationTransition::SlideUp`.
/// It moves the whole screen with its bar, and the screen below it, on a push and on a pop. It does not move the element itself.
Chain operator|(Chain chain,
                NavigationTransition transition);

} // namespace composi::ui
