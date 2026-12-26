#include "composi/ui/toast.hpp"

#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/locals.hpp"
#include "composi/ui/platform/look.hpp"
#include "composi/ui/platform/overlay.hpp"
#include "composi/ui/platform/platform.hpp"
#include "composi/ui/widgets.hpp"
#include "icons.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/effect.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <memory>
#include <utility>

namespace composi::ui {

ToastStyle const ToastStyle::Panel{[](ToastStyleConfiguration const &configuration) {
    Row({.spacing = 10}, [=] {
        if (configuration.role == ToastRole::Error) {
            icon(Icon::Alert, 16) | Foreground{kErrorRed};
        }
        configuration.text();
        if (configuration.has_action) {
            configuration.action_button([=] {
                configuration.action_label()
                   | Font{.weight = Weight::Medium}
                   | Foreground{accent_color()}
                   | MaxLines{1};
            });
        }
        configuration.close_button([] {
            icon(Icon::Close, 12) | Foreground{kTextGray};
        });
    }) | Padding{14, 10}
       | Background{[] {
             Fill(
                RoundedRectangle{10},
                Material{
                    MaterialKind::Popover,
                    Blend::WithinWindow,
                    panel_appearance(),
                },
                Border{kLineGray});
         }}
       | Shadow{
           .color = {0, 0, 0, 0.25},
           .radius = 12,
           .offset = {0, 4},
       };
}};

namespace {

constexpr std::size_t kMostToasts = 3;
constexpr double kSeconds = 5;

Local<ToastStyle> const toast_style{ToastStyle::Panel}; // after the style, because it copies it

double seconds_of(Toast const &toast) {
    bool const waits = toast.role == ToastRole::Error && toast.action.run;
    return toast.seconds.value_or(waits ? kInfinity : kSeconds);
}

Component const toast_view([](Toasts toasts,
                              std::shared_ptr<Toasts::Item const> item,
                              State<bool> hovered) {
    auto const close = [=] {
        toasts.close(item->id);
    };

    Effect(item->id, [=] {
        announce(item->toast.text, item->toast.role == ToastRole::Error);
    });
    // The whole time starts again after the pointer leaves.
    Effect(item->id, [=]() -> std::function<void()> {
        double const seconds = seconds_of(item->toast);
        auto const alive = std::make_shared<bool>(true);
        if (!*hovered && std::isfinite(seconds)) {
            run_after(seconds, [=] {
                if (*alive) {
                    close();
                }
            });
        }
        return [=] {
            *alive = false;
        };
    });

    draw_control<ToastStyleConfiguration>(
       toast_style.current(),
       {
           .text = [=] {
               return Text(item->toast.text);
           },
           .role = item->toast.role,
           .action_label = [=] {
               return Text(item->toast.action.label);
           },
           .has_action = item->toast.action.run != nullptr,
           .action_button = [=](NodeBuilder content) {
               return Box(std::move(content))
                      | OnClick{[=] {
                            close();
                            item->toast.action.run();
                        }}
                      | Accessibility{
                          .role = Role::Button,
                          .label = item->toast.action.label,
                      };
           },
           .close_button = [=](NodeBuilder content) {
               return Box(std::move(content))
                      | OnClick{close}
                      | Accessibility{
                          .role = Role::Button,
                          .label = "Close",
                      };
           },
       })
       | Frame{.max_width = 440}
       | Transition{.offset = {0, 12}};
});

} // namespace

Chain operator|(Chain chain,
                ToastStyle style) {
    return wrap_locals(std::move(chain), {toast_style.with(std::move(style))});
}

void Toasts::show(Toast toast) const {
    static std::size_t last_id = 0;
    auto item = std::make_shared<Item const>(Item{
        .id = ++last_id,
        .toast = std::move(toast),
    });
    Items next = items_.peek();
    auto const same = std::ranges::find_if(next, [&](auto const &open) {
        return !open->toast.key.empty() && open->toast.key == item->toast.key;
    });
    if (same != next.end()) {
        *same = std::move(item);
    } else {
        if (next.size() >= kMostToasts) {
            auto const closes = std::ranges::find_if(next, [](auto const &open) {
                return std::isfinite(seconds_of(open->toast));
            });
            next.erase(closes != next.end() ? closes : next.begin());
        }
        next.push_back(std::move(item));
    }
    items_ = std::move(next);
}

void Toasts::close(std::size_t id) const {
    Items next = items_.peek();
    std::erase_if(next, [&](auto const &open) {
        return open->id == id;
    });
    items_ = std::move(next);
}

Chain operator|(Chain chain,
                ShowToasts show) {
    return std::move(chain)
           | Overlay{{Align::Center, Align::End}, [toasts = show.toasts] {
                         component([=] {
                             State hovered{false};
                             auto const items = toasts.items();
                             Column({.spacing = 8}, [=] {
                                 for (auto const &item : items) {
                                     Keyed(
                                        item->id,
                                        toast_view,
                                        toasts,
                                        item,
                                        hovered);
                                 }
                             }) | Hovered{hovered}
                                | Animated{items}
                                | Padding{16};
                         });
                     }};
}

} // namespace composi::ui
