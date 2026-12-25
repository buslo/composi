#include "composi/ui/tab_view.hpp"

#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/locals.hpp"
#include "composi/ui/platform/look.hpp"
#include "composi/ui/platform/platform.hpp"
#include "drawn_controls.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/remember.hpp"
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

constexpr double kSidebar = 180;

} // namespace

TabViewStyle const TabViewStyle::Top{[](TabViewStyleConfiguration const &configuration) {
    Column([=] {
        Row({.spacing = 4}, [=] {
            for (std::size_t i = 0; i < configuration.tabs.size(); ++i) {
                bool const on = configuration.selected_index == std::optional(i);
                TabLabel const label = configuration.tabs[i];
                configuration.tab(i, [=] {
                    Chain content = Column({.spacing = 3}, [=] {
                        if (!label.icon.empty()) {
                            Image(label.icon) | Frame{20, 20};
                        }
                        label.title()
                           | Font{.size = 11}
                           | MaxLines{1};
                    });
                    (on ? std::move(content) | Foreground{accent_color()} : std::move(content))
                       | Padding{
                           10,
                           5,
                       }
                       | Background{[=] {
                             Fill(RoundedRectangle{6}, on ? kBoxGray : Color{0.5, 0.5, 0.5, 0});
                         }};
                });
            }
        }) | Padding{8, 6}
           | fade(false, configuration.is_enabled);
        Fill(Rectangle{}, kLineGray) | Frame{.height = 1};
        configuration.pages();
    });
}};

TabViewStyle const TabViewStyle::Segments{[](TabViewStyleConfiguration const &configuration) {
    Column([=] {
        Row([=] {
            for (std::size_t i = 0; i < configuration.tabs.size(); ++i) {
                configuration.tab(i, [=] {
                    segment(
                       configuration.tabs[i].title,
                       configuration.selected_index == std::optional(i));
                });
            }
        })
           | Background{[] {
                 Fill(RoundedRectangle{6}, kButtonGray);
             }}
           | Padding{8, 10}
           | fade(false, configuration.is_enabled);
        Fill(Rectangle{}, kLineGray) | Frame{.height = 1};
        configuration.pages();
    });
}};

TabViewStyle const TabViewStyle::Sidebar{[](TabViewStyleConfiguration const &configuration) {
    Row([=] {
        Column({.spacing = 2}, [=] {
            for (std::size_t i = 0; i < configuration.tabs.size(); ++i) {
                bool const on = configuration.selected_index == std::optional(i);
                TabLabel const label = configuration.tabs[i];
                configuration.tab(i, [=] {
                    Row({.spacing = 8}, [=] {
                        if (!label.icon.empty()) {
                            Image(label.icon)
                               | Frame{16, 16}
                               | Foreground{accent_color()};
                        }
                        label.title() | MaxLines{1};
                    }) | Padding{8, 6}
                       | Frame{
                           .width = kInfinity,
                           .align = {Align::Start, Align::Center},
                       }
                       | Background{[=] {
                             Fill(RoundedRectangle{6}, on ? kButtonGray : Color{0.5, 0.5, 0.5, 0});
                         }};
                });
            }
        }) | Padding{8}
           | Frame{
               .width = kSidebar,
               .height = kInfinity,
               .align = {Align::Start, Align::Start},
           }
           | fade(false, configuration.is_enabled);
        Fill(Rectangle{}, kLineGray) | Frame{.width = 1};
        configuration.pages();
    });
}};

namespace {

Local<TabViewStyle> const tab_view_style{TabViewStyle::Top}; // after the style, because it copies it

} // namespace

Chain operator|(Chain chain,
                TabViewStyle style) {
    return wrap_locals(std::move(chain), {tab_view_style.with(std::move(style))});
}

Chain detail::tab_view(std::vector<AnyTabPage> pages,
                       std::function<std::optional<std::size_t>()> selected,
                       std::function<void(std::size_t)> select) {
    return component([=] {
        // The keys of the pages that were visible once. The others do not exist yet.
        auto const started = remember([] {
            return std::make_shared<std::vector<std::size_t>>();
        });
        std::optional<std::size_t> const index = selected();
        std::erase_if(*started, [&](std::size_t key) {
            return !std::ranges::contains(
               pages,
               key,
               &AnyTabPage::key);
        });
        if (index && !std::ranges::contains(*started, pages[*index].key)) {
            started->push_back(pages[*index].key);
        }

        TabViewStyleConfiguration configuration{
            .selected_index = index,
            .is_enabled = !is_disabled.current(),
        };
        for (AnyTabPage const &page : pages) {
            configuration.tabs.push_back({
                .title = [content = page.label.content()] {
                    return Row({.spacing = 6}, content);
                },
                .icon = page.icon,
            });
        }
        configuration.tab = [=](std::size_t i, NodeBuilder content) {
            Chain tab = Box(std::move(content))
                        | OnClick{[=] {
                              select(i);
                          }}
                        | Accessibility{
                            .role = Role::RadioButton,
                            .label = i < pages.size() ? pages[i].label.text() : "",
                            .selected = index == std::optional(i),
                        };
            // Around each tab and not around the whole view, because a page needs its own keys.
            return control_keys(
               std::move(tab),
               KeyFocus::Inside,
               [=](KeyPress const &press) {
                   int const step = press.key == kRightKey || press.key == kDownKey ? 1 : press.key == kLeftKey || press.key == kUpKey ? -1
                                                                                                                                       : 0;
                   if (step == 0 || pages.empty()) {
                       return false;
                   }
                   int const last = static_cast<int>(pages.size()) - 1;
                   select(static_cast<std::size_t>(std::clamp(
                      static_cast<int>(index.value_or(0)) + step,
                      0,
                      last)));
                   return true;
               });
        };
        configuration.pages = [=, now = *started] {
            return Box([=] {
                       for (std::size_t i = 0; i < pages.size(); ++i) {
                           if (std::ranges::contains(now, pages[i].key)) {
                               NodePtr page = (Box(pages[i].content)
                                               | Frame{
                                                   kInfinity,
                                                   kInfinity,
                                               }
                                               | KeptAlive{.hidden = index != std::optional(i)})
                                                 .release();
                               page->key = pages[i].key;
                               BuildContext::emit(std::move(page));
                           }
                       }
                   })
                   | Frame{kInfinity, kInfinity};
        };
        draw_control<TabViewStyleConfiguration>(tab_view_style.current(), std::move(configuration));
    });
}

} // namespace composi::ui
