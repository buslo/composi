#include "composi/ui/navigation.hpp"

#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/look.hpp"
#include "composi/ui/platform/platform.hpp"
#include "icons.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/effect.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/reactive/state.hpp"
#include "composi/ui/widgets.hpp"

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
        return Box([=] { ProvideLocal(screen_info, info, content); }) | Frame{kInfinity, kInfinity};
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

Chain detail::navigation_stack(std::function<std::vector<AnyScreen>()> screens, std::function<void()> back) {
    return component([=] {
        auto const all = std::make_shared<std::vector<AnyScreen> const>(screens());
        // Here and not in the screen, because the next screen shows the title of this one.
        std::vector<std::shared_ptr<ScreenInfo>> infos;
        for (AnyScreen const &screen : *all) {
            key(screen.id, [&] { infos.push_back(remember([] { return std::make_shared<ScreenInfo>(); })); });
        }
        NavigationTransition const from_style = navigation_style.current().transition();
        NavigationTransition const front = (*infos.back()->transition).value_or(from_style);
        for (std::size_t i = 0; i + 1 < infos.size(); ++i) {
            infos[i]->cover = front;
        }
        Box([=] {
            for (std::size_t i = 0; i < all->size(); ++i) {
                AnyScreen const &screen = (*all)[i];
                NodePtr page = (component([content = screen.content, info = infos[i], previous = i > 0 ? infos[i - 1] : nullptr, back] { draw_screen(content, info, previous, back); })
                                | Frame{kInfinity, kInfinity} | KeptAlive{.hidden = i + 1 < all->size(), .transition = infos[i]->cover.value_or(from_style).below}
                                | Frame{kInfinity, kInfinity} | (*infos[i]->transition).value_or(from_style).top) // the second Frame keeps its size and its place while the screen is hidden
                                   .release();
                page->key = screen.id;
                BuildContext::emit(std::move(page));
            }
        }) | Frame{kInfinity, kInfinity} | Clip{Rectangle{}}; // a screen that moves must not cover what is next to the stack
    });
}

} // namespace composi::ui
