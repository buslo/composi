#include "composi/ui/navigation.hpp"

#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/look.hpp"
#include "composi/ui/platform/platform.hpp"
#include "icons.hpp"
#include "split_panes.hpp"
#include "toolbar.hpp"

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
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

constexpr double kBarHeight = 44;

/// A function has no ==, so each new one gets a number.
struct Actions {
    NodeBuilder content;
    std::size_t version = 0;
    bool operator==(Actions const &other) const {
        return version == other.version;
    }
};

/// A part of the bar that the screen declares.
struct Slot {
    State<bool> has{false};
    State<Actions> content{Actions{}};
    std::size_t owner = 0;
};

/// What a screen tells its bar and the stack. The modifiers write it.
struct ScreenInfo {
    Slot title;
    Slot actions;
    Slot toolbar;
    Slot search;
    State<std::optional<NavigationTransition>> transition{std::nullopt};
    // The modifier that wrote last. An old one goes away after a new one came, and must not remove the new value.
    std::size_t transition_owner = 0;

    /// The transition of the last screen in front of this one. It stays after a pop, because this screen then comes back with it.
    std::optional<NavigationTransition> cover = {};

    /// The transition of the screen that this one replaced, or nothing after a normal push.
    std::optional<NavigationTransition> replaced = {};

    bool is_known = false; // false in the first run with this screen
    bool hidden = false;
    // What changed `hidden` the last time, if it was not the path.
    bool changes_at_once = false; // the width
    bool is_sidebar = false;      // the app, which hid the sidebar or showed it
};

Local<std::shared_ptr<ScreenInfo>> const screen_info{nullptr};

/// The look of our own back buttons.
void back_label(NodeBuilder const &text) {
    State hovered{false};
    Row({.spacing = 2}, [=] {
        icon(Icon::ChevronLeft, 18);
        text();
    }) | MaxLines{1}
       | Padding{5}
       | Background{[=] {
             Fill(RoundedRectangle{6}, *hovered ? kButtonGray : Color{0.5, 0.5, 0.5, 0});
         }}
       | Hovered{hovered};
}

} // namespace

NavigationStyle const NavigationStyle::Bar{[](NavigationStyleConfiguration const &configuration) {
    bool const has_bar = configuration.can_go_back || configuration.has_actions || configuration.has_title;
    Column([=] {
        if (has_bar) {
            Row({.spacing = 8}, [=] {
                if (configuration.can_go_back) {
                    configuration.back_button([] {
                        component([] {
                            back_label({});
                        });
                    });
                }
                configuration.title()
                   | Font{
                       .size = 15,
                       .weight = Weight::Semibold,
                   }
                   | MaxLines{1};
                Spacer();
                configuration.actions();
            }) | Padding{12, 0}
               | Frame{
                   .width = kInfinity,
                   .height = kBarHeight,
               };
        }
        if (configuration.has_search) {
            configuration.search() | Padding{
                12,
                has_bar ? 0.0 : 10.0,
                12,
                10,
            };
        }
        if (has_bar || configuration.has_search) {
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
                        component([=] {
                            back_label([=] {
                                configuration.has_previous_title ? configuration.previous_title() : Text("Back");
                            });
                        }) | Foreground{accent_color()};
                    });
                }
                Spacer();
                configuration.actions();
            }) | Padding{12, 0}
               | Frame{
                   .width = kInfinity,
                   .height = kBarHeight,
               };
        }
        if (configuration.has_title) {
            configuration.title()
               | Font{
                   .size = 26,
                   .weight = Weight::Bold,
               }
               | MaxLines{1}
               | Padding{12, 8}
               | Frame{
                   .width = kInfinity,
                   .align = {Align::Start, Align::Center},
               };
        }
        if (configuration.has_search) {
            configuration.search() | Padding{12, 0, 12, 10};
        }
        configuration.screen();
    });
}};

namespace {

Local<NavigationStyle> const navigation_style{NavigationStyle::Bar}; // after the style, because it copies it

/// The bar and the content of one screen. `previous` is null for the first one.
void draw_screen(NodeBuilder const &content,
                 std::shared_ptr<ScreenInfo> const &info,
                 std::shared_ptr<ScreenInfo> const &previous,
                 std::function<void()> const &back) {
    NavigationStyleConfiguration configuration{
        .has_title = *info->title.has,
        .has_previous_title = previous && *previous->title.has,
        .can_go_back = previous != nullptr,
        .has_actions = *info->actions.has || *info->toolbar.has,
        .has_search = *info->search.has,
    };
    // The content has its own component, so a new title does not run the style again.
    configuration.title = [=] {
        return Row({.spacing = 6}, [=] {
            (*info->title.content).content();
        });
    };
    configuration.previous_title = [=] {
        return Row({.spacing = 6}, [=] {
            if (previous) {
                (*previous->title.content).content();
            }
        });
    };
    configuration.back_button = [=](NodeBuilder label) {
        return Box(std::move(label))
               | OnClick{back}
               | Accessibility{.label = "Back"}
               | Shortcut{back_shortcut()};
    };
    // Its own component. Each run of the content gives new actions, so a reader of them must not run the content again.
    configuration.actions = [=] {
        return Row({.spacing = 8}, [=] {
            (*info->actions.content).content();
            (*info->toolbar.content).content();
        });
    };
    configuration.search = [=] {
        return Box([=] {
            (*info->search.content).content();
        });
    };
    configuration.screen = [=] {
        NodePtr screen = (Box([=] {
                              ProvideLocal(
                                 screen_info,
                                 info,
                                 content);
                          })
                          | Frame{kInfinity, kInfinity})
                            .release();
        screen->key = 0; // a style can add and remove its bar, and the screen must keep its State when its order changes
        return Chain{std::move(screen)};
    };
    draw_control<NavigationStyleConfiguration>(
       navigation_style.current(),
       std::move(configuration));
}

/// A modifier that writes `value` to the screen around it while the element exists.
template <class T>
Chain tell(Chain chain,
           T value,
           State<T> ScreenInfo::*state,
           std::size_t ScreenInfo::*owner) {
    return component_around(std::move(chain), [=](NodePtr const &wrapped) {
        auto const info = screen_info.current();
        auto const id = remember([] {
            return detail::next_screen_id();
        });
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

/// A modifier that puts `content` into the bar of the screen around it while the element exists. Null content is the same as none.
Chain fill(Chain chain,
           NodeBuilder content,
           Slot ScreenInfo::*slot) {
    return component_around(std::move(chain), [=](NodePtr const &wrapped) {
        auto const info = screen_info.current();
        auto const id = remember([] {
            return detail::next_screen_id();
        });
        std::size_t const version = detail::next_screen_id();
        Effect(version, [=] {
            if (info) {
                Slot &own = (*info).*slot;
                own.owner = id;
                own.has = static_cast<bool>(content);
                own.content = Actions{content, version};
            }
        });
        Effect(slot, [=] { // another modifier can take the place of this one, and then has the same component
            return [=] {
                if (info && ((*info).*slot).owner == id) {
                    ((*info).*slot).has = false;
                    ((*info).*slot).content = Actions{};
                }
            };
        });
        BuildContext::emit(wrapped);
    });
}

} // namespace

Chain operator|(Chain chain,
                NavigationStyle style) {
    return wrap_locals(std::move(chain), {navigation_style.with(std::move(style))});
}

Chain operator|(Chain chain,
                NavigationTitle title) {
    return fill(
       std::move(chain),
       title.title.content(),
       &ScreenInfo::title);
}

Chain operator|(Chain chain,
                NavigationTransition transition) {
    return tell(
       std::move(chain),
       std::optional(transition),
       &ScreenInfo::transition,
       &ScreenInfo::transition_owner);
}

Chain operator|(Chain chain,
                NavigationActions actions) {
    return fill(
       std::move(chain),
       std::move(actions.content),
       &ScreenInfo::actions);
}
Chain operator|(Chain chain,
                Toolbar toolbar) {
    return fill(
       std::move(chain),
       [items = std::move(toolbar.items)] {
           toolbar_items(items);
       },
       &ScreenInfo::toolbar);
}
Chain operator|(Chain chain,
                Searchable searchable) {
    return fill(
       std::move(chain),
       [searchable] {
           SearchField(searchable.text, searchable.options);
       },
       &ScreenInfo::search);
}

std::size_t detail::next_screen_id() {
    static std::size_t count = 0; // on the one UI thread
    return ++count;
}

namespace {

/// The sidebar moves out over the left edge, together with the line. The space of its pane closes with the same time and curve.
constexpr AnimationOptions kSidebarAnimation{};
AsymmetricTransition const kSidebarMotion{
    .enter = {
        .opacity = 1,
        .offset_fraction = {-1, 0},
        .animation = kSidebarAnimation,
    },
    .exit = {
        .opacity = 1,
        .offset_fraction = {-1, 0},
        .animation = kSidebarAnimation,
    },
};

/// What the last run of a stack leaves for the next one.
struct LastRun {
    std::size_t front = 0; // the id of the screen in front
    NavigationTransition transition;
    std::size_t columns = 1;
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

/// Runs in the component of the stack. The last column is the stack. Each column before it has one screen, which is always visible.
std::vector<Page> make_pages(std::vector<detail::AnyScreen> const &screens,
                             std::size_t columns,
                             bool sidebar_hidden) {
    auto &last = remember([] {
        return LastRun{};
    });
    NavigationTransition const from_style = navigation_style.current().transition();
    std::size_t const first = columns - 1; // of the stack

    // Here and not in the screen, because the next screen shows the title of this one.
    std::vector<std::shared_ptr<ScreenInfo>> infos;
    for (detail::AnyScreen const &screen : screens) {
        key(screen.id, [&] {
            infos.push_back(remember([] {
                return std::make_shared<ScreenInfo>();
            }));
        });
    }
    // The first screen of a column has no motion, because a click in a list only replaces what is next to it.
    auto const transition_of = [&](std::size_t i) {
        return columns > 1 && i <= first ? NavigationTransition::None : (*infos[i]->transition).value_or(from_style);
    };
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
        bool const hidden = i >= first ? !is_front : i == 0 && sidebar_hidden;
        if (hidden != std::exchange(info.hidden, hidden)) {
            info.is_sidebar = i < first && columns == last.columns;
            info.changes_at_once = !info.is_sidebar && i + 1 < std::max(columns, last.columns);
        }
        NavigationTransition const own = transition_of(i);
        pages.push_back({
            .screen = screens[i],
            .info = infos[i],
            .previous = i > first ? infos[i - 1] : nullptr,
            .hidden = hidden,
            // A screen that replaces another one comes from the side where the other one does not go.
            .top = {
                .enter = info.replaced ? info.replaced->below.enter : own.top.enter,
                .exit = own.top.exit,
            },
            .below = info.is_sidebar ? kSidebarMotion : info.changes_at_once ? NavigationTransition::None.below
                                                                             : info.cover.value_or(from_style).below,
        });
    }
    last = {
        screens.back().id,
        front,
        columns,
    };
    return pages;
}

void draw_page(Page const &page,
               std::function<void()> const &back) {
    NodePtr node = (component([content = page.screen.content, info = page.info, previous = page.previous, back] {
                        draw_screen(
                           content,
                           info,
                           previous,
                           back);
                    })
                    | Frame{kInfinity, kInfinity}
                    | KeptAlive{
                        .hidden = page.hidden,
                        .transition = page.below,
                    }
                    | Frame{kInfinity, kInfinity}
                    | page.top) // the second Frame keeps its size and its place while the screen is hidden
                      .release();
    node->key = page.screen.id;
    BuildContext::emit(std::move(node));
}

/// The place of the pages. A screen that moves must not cover what is next to it.
Chain page_box(NodeBuilder content) {
    return Box(std::move(content))
           | Frame{kInfinity, kInfinity}
           | Clip{Rectangle{}};
}

} // namespace

Chain detail::navigation_stack(std::function<std::vector<AnyScreen>()> screens,
                               std::function<void()> back) {
    return component([=] {
        page_box([=, pages = make_pages(
                        screens(),
                        1,
                        false)] {
            for (Page const &page : pages) {
                draw_page(page, back);
            }
        });
    });
}

Chain detail::navigation_split_view(std::function<std::vector<AnyScreen>()> screens,
                                    std::function<void()> back,
                                    State<double> width,
                                    NavigationSplitViewOptions options) {
    return component([=] {
        SizeTier const tier = window_metrics.current().width_tier;
        std::size_t const columns = tier < options.split_from ? 1 : !options.list || tier < options.list->split_from ? 2
                                                                                                                     : 3;
        auto const pages = make_pages(
           screens(),
           columns,
           options.hidden);

        /// The screens [from, to), or the placeholder if this column is empty.
        auto const column = [=](std::size_t from,
                                std::size_t to,
                                NodeBuilder const &placeholder) -> NodeBuilder {
            return [=] {
                page_box([=] {
                    if (placeholder && pages.size() <= from) {
                        Box(placeholder) | Frame{kInfinity, kInfinity};
                    }
                    for (std::size_t i = from; i < std::min(to, pages.size()); ++i) {
                        draw_page(pages[i], back);
                    }
                });
            };
        };
        NodeBuilder const second = columns > 1 ? options.placeholder : NodeBuilder{};
        NodeBuilder const third = columns > 2 ? options.detail_placeholder : NodeBuilder{};

        SplitViewOptions split{
            .min = options.min,
            .max = options.max,
            .min_rest = options.min_rest,
            .hidden = options.hidden,
            .line = options.line,
        };
        if (!options.list) {
            split_panes(
               width,
               split,
               columns == 1,
               column(
                  0,
                  1,
                  {}),
               column(
                  1,
                  pages.size(),
                  second))
               | Animated{options.hidden, kSidebarAnimation};
            return;
        }
        // The second screen has its own pane in each form, so it stays in its place in the tree.
        SplitViewOptions const inside{
            .min = options.list->min,
            .max = options.list->max,
            .min_rest = options.min_rest,
            .line = options.line,
        };
        if (columns == 3) {
            split.min_rest += options.list->min + 1; // and the line
        }
        split_panes(
           width,
           split,
           columns == 1,
           column(
              0,
              1,
              {}),
           [=] {
               split_panes(
                  options.list->width,
                  inside,
                  columns < 3,
                  column(
                     1,
                     2,
                     second),
                  column(
                     2,
                     pages.size(),
                     third));
           })
           | Animated{options.hidden, kSidebarAnimation};
    });
}

} // namespace composi::ui
