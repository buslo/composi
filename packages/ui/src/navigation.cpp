#include "composi/ui/navigation.hpp"

#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/look.hpp"
#include "composi/ui/platform/platform.hpp"
#include "icons.hpp"
#include "split_panes.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/effect.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/reactive/state.hpp"
#include "composi/ui/widgets.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

constexpr double kBarHeight = 44;

/// A function has no ==, so each new one gets a number.
struct Actions {
    NodeBuilder content;
    std::size_t version = 0;
    bool operator==(Actions const &other) const { return version == other.version; }
};

/// What a screen tells its bar and the stack. The modifiers write it.
struct ScreenInfo {
    State<std::string> title{""};
    State<bool> has_actions{false};
    State<Actions> actions{Actions{}};
    State<std::optional<NavigationTransition>> transition{std::nullopt};
    // The modifier that wrote last. An old one goes away after a new one came, and must not remove the new value.
    std::size_t title_owner = 0;
    std::size_t actions_owner = 0;
    std::size_t transition_owner = 0;

    /// The transition of the last screen in front of this one. It stays after a pop, because this screen then comes back with it.
    std::optional<NavigationTransition> cover = {};

    /// The transition of the screen that this one replaced, or nothing after a normal push.
    std::optional<NavigationTransition> replaced = {};

    bool is_known = false; // false in the first run with this screen
    bool hidden = false;
    bool changes_at_once = false; // the last change of `hidden` came from the width or from the sidebar, and not from the path
};

Local<std::shared_ptr<ScreenInfo>> const screen_info{nullptr};

/// The look of our own back buttons.
void back_label(std::string const &text) {
    State hovered{false};
    Row({.spacing = 2}, [=] {
        icon(Icon::ChevronLeft, 18);
        if (!text.empty()) {
            Text(text) | MaxLines{1};
        }
    }) | Padding{5} | Background{[=] { Fill(RoundedRectangle{6}, *hovered ? kButtonGray : Color{0.5, 0.5, 0.5, 0}); }}
        | Hovered{hovered};
}

} // namespace

NavigationStyle const NavigationStyle::Bar{[](NavigationStyleConfiguration const &configuration) {
    Column([=] {
        if (configuration.can_go_back || configuration.has_actions || !configuration.title.empty()) {
            Row({.spacing = 8}, [=] {
                if (configuration.can_go_back) {
                    configuration.back_button([] { component([] { back_label(""); }); });
                }
                Text(configuration.title) | Font{.size = 15, .weight = Weight::Semibold} | MaxLines{1};
                Spacer();
                configuration.actions();
            }) | Padding{12, 0} | Frame{.width = kInfinity, .height = kBarHeight};
            Fill(Rectangle{}, kLineGray) | Frame{.height = 1};
        }
        configuration.screen();
    });
}};

NavigationStyle const NavigationStyle::LargeTitle{[](NavigationStyleConfiguration const &configuration) {
    Column([=] {
        if (configuration.can_go_back || configuration.has_actions) {
            Row({.spacing = 8}, [=] {
                if (configuration.can_go_back) {
                    configuration.back_button([=] {
                        component([title = configuration.previous_title] { back_label(title.empty() ? "Back" : title); }) | Foreground{accent_color()};
                    });
                }
                Spacer();
                configuration.actions();
            }) | Padding{12, 0} | Frame{.width = kInfinity, .height = kBarHeight};
        }
        if (!configuration.title.empty()) {
            Text(configuration.title) | Font{.size = 26, .weight = Weight::Bold} | MaxLines{1} | Padding{12, 8}
                | Frame{.width = kInfinity, .align = {Align::Start, Align::Center}};
        }
        configuration.screen();
    });
}};

namespace {

Local<NavigationStyle> const navigation_style{NavigationStyle::Bar}; // after the style, because it copies it

/// The bar and the content of one screen. `previous` is null for the first one.
void draw_screen(NodeBuilder const &content, std::shared_ptr<ScreenInfo> const &info, std::shared_ptr<ScreenInfo> const &previous, std::function<void()> const &back) {
    NavigationStyleConfiguration configuration{
        .title = *info->title,
        .previous_title = previous ? *previous->title : "",
        .can_go_back = previous != nullptr,
        .has_actions = *info->has_actions,
    };
    configuration.back_button = [=](NodeBuilder label) {
        return Box(std::move(label)) | OnClick{back} | Accessibility{.label = "Back"} | Shortcut{back_shortcut()};
    };
    // Its own component. Each run of the content gives new actions, so a reader of them must not run the content again.
    configuration.actions = [=] { return Row({.spacing = 8}, [=] { (*info->actions).content(); }); };
    configuration.screen = [=] {
        NodePtr screen = (Box([=] { ProvideLocal(screen_info, info, content); }) | Frame{kInfinity, kInfinity}).release();
        screen->key = 0; // a style can add and remove its bar, and the screen must keep its State when its order changes
        return Chain{std::move(screen)};
    };
    draw_control<NavigationStyleConfiguration>(navigation_style.current(), std::move(configuration));
}

/// A modifier that writes `value` to the screen around it while the element exists.
template <class T>
Chain tell(Chain chain, T value, State<T> ScreenInfo::*state, std::size_t ScreenInfo::*owner) {
    return component_around(std::move(chain), [=](NodePtr const &wrapped) {
        auto const info = screen_info.current();
        auto const id = remember([] { return detail::next_screen_id(); });
        Effect(value, [=] {
            if (info) {
                (*info).*owner = id;
                (*info).*state = value;
            }
        });
        Effect([=] {
            return [=] {
                if (info && (*info).*owner == id) {
                    (*info).*state = T{};
                }
            };
        });
        BuildContext::emit(wrapped);
    });
}

} // namespace

Chain operator|(Chain chain, NavigationStyle style) { return wrap_locals(std::move(chain), {navigation_style.with(std::move(style))}); }

Chain operator|(Chain chain, NavigationTitle title) {
    return tell(std::move(chain), std::move(title.title), &ScreenInfo::title, &ScreenInfo::title_owner);
}

Chain operator|(Chain chain, NavigationTransition transition) {
    return tell(std::move(chain), std::optional(transition), &ScreenInfo::transition, &ScreenInfo::transition_owner);
}

Chain operator|(Chain chain, NavigationActions actions) {
    return component_around(std::move(chain), [content = std::move(actions.content)](NodePtr const &wrapped) {
        auto const info = screen_info.current();
        auto const id = remember([] { return detail::next_screen_id(); });
        std::size_t const version = detail::next_screen_id();
        Effect(version, [=] {
            if (info) {
                info->actions_owner = id;
                info->has_actions = true;
                info->actions = Actions{content, version};
            }
        });
        Effect([=] {
            return [=] {
                if (info && info->actions_owner == id) {
                    info->has_actions = false;
                    info->actions = Actions{};
                }
            };
        });
        BuildContext::emit(wrapped);
    });
}

std::size_t detail::next_screen_id() {
    static std::size_t count = 0; // on the one UI thread
    return ++count;
}

namespace {

/// What the last run of a stack leaves for the next one.
struct LastRun {
    std::size_t front = 0; // the id of the screen in front
    NavigationTransition transition;
    bool is_split = false;
};

/// One open screen, with its place in the stack.
struct Page {
    detail::AnyScreen screen;
    std::shared_ptr<ScreenInfo> info;
    std::shared_ptr<ScreenInfo> previous; // the one that the back button opens, or null
    bool hidden;
    AsymmetricTransition top;
    AsymmetricTransition below;
};

/// Runs in the component of the stack. With `is_split`, the first screen has its own place, and the second one is the first of the stack.
std::vector<Page> make_pages(std::vector<detail::AnyScreen> const &screens, bool is_split, bool sidebar_hidden) {
    auto &last = remember([] { return LastRun{}; });
    NavigationTransition const from_style = navigation_style.current().transition();
    std::size_t const first = is_split ? 1 : 0;

    // Here and not in the screen, because the next screen shows the title of this one.
    std::vector<std::shared_ptr<ScreenInfo>> infos;
    for (detail::AnyScreen const &screen : screens) {
        key(screen.id, [&] { infos.push_back(remember([] { return std::make_shared<ScreenInfo>(); })); });
    }
    // The first screen in its own place has no motion, because a click in the sidebar only replaces the other side.
    auto const transition_of = [&](std::size_t i) { return is_split && i <= first ? NavigationTransition::None : (*infos[i]->transition).value_or(from_style); };
    NavigationTransition const front = transition_of(infos.size() - 1);
    bool const front_left = last.front != 0 && !std::ranges::contains(screens, last.front, &detail::AnyScreen::id);

    std::vector<Page> pages;
    for (std::size_t i = 0; i < screens.size(); ++i) {
        ScreenInfo &info = *infos[i];
        if (!std::exchange(info.is_known, true) && front_left) {
            info.replaced = last.transition;
        }
        bool const is_front = i + 1 == screens.size();
        if (!is_front) {
            info.cover = front;
        }
        bool const hidden = is_split && i == 0 ? sidebar_hidden : !is_front;
        if (hidden != std::exchange(info.hidden, hidden)) {
            info.changes_at_once = i == 0 && (is_split || last.is_split);
        }
        NavigationTransition const own = transition_of(i);
        pages.push_back({
            .screen = screens[i],
            .info = infos[i],
            .previous = i > first ? infos[i - 1] : nullptr,
            .hidden = hidden,
            // A screen that replaces another one comes from the side where the other one does not go.
            .top = {.enter = info.replaced ? info.replaced->below.enter : own.top.enter, .exit = own.top.exit},
            .below = info.changes_at_once ? NavigationTransition::None.below : info.cover.value_or(from_style).below,
        });
    }
    last = {screens.back().id, front, is_split};
    return pages;
}

void draw_page(Page const &page, std::function<void()> const &back) {
    NodePtr node = (component([content = page.screen.content, info = page.info, previous = page.previous, back] { draw_screen(content, info, previous, back); })
                    | Frame{kInfinity, kInfinity} | KeptAlive{.hidden = page.hidden, .transition = page.below}
                    | Frame{kInfinity, kInfinity} | page.top) // the second Frame keeps its size and its place while the screen is hidden
                       .release();
    node->key = page.screen.id;
    BuildContext::emit(std::move(node));
}

/// The place of the pages. A screen that moves must not cover what is next to it.
Chain page_box(NodeBuilder content) { return Box(std::move(content)) | Frame{kInfinity, kInfinity} | Clip{Rectangle{}}; }

} // namespace

Chain detail::navigation_stack(std::function<std::vector<AnyScreen>()> screens, std::function<void()> back) {
    return component([=] {
        page_box([=, pages = make_pages(screens(), false, false)] {
            for (Page const &page : pages) {
                draw_page(page, back);
            }
        });
    });
}

Chain detail::navigation_split_view(std::function<std::vector<AnyScreen>()> screens, std::function<void()> back, State<double> width, NavigationSplitViewOptions options) {
    return component([=] {
        State const collapsed{false}; // the first layout writes it
        bool const is_split = !*collapsed;
        auto const pages = make_pages(screens(), is_split, options.hidden);
        SplitViewOptions const split{.min = options.min, .max = options.max, .min_rest = options.min_rest, .hidden = options.hidden, .line = options.line};
        split_panes(
            width, split, collapsed,
            [=] { page_box([=] { draw_page(pages[0], back); }); },
            [=] {
                page_box([=] {
                    if (is_split && pages.size() == 1) {
                        Box(options.placeholder) | Frame{kInfinity, kInfinity};
                    }
                    for (std::size_t i = 1; i < pages.size(); ++i) {
                        draw_page(pages[i], back);
                    }
                });
            });
    });
}

} // namespace composi::ui
