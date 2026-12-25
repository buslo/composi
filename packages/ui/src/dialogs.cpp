// Popover, Sheet, and Alert. The platform shows the panel, see overlay.hpp.
#include "composi/ui/platform/overlay.hpp"

#include "composi/ui/widgets.hpp"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

void alert_button(State<bool> const &open,
                  AlertButton const &button,
                  bool is_default) {
    ButtonStyle const style = button.role == AlertRole::Destructive ? ButtonStyle::Destructive : is_default ? ButtonStyle::Primary
                                                                                                            : ButtonStyle::Normal;
    auto const click = [open, action = button.action] {
        open = false;
        if (action) {
            action();
        }
    };
    Chain chain = Button(
       [label = button.label] {
           Text(label) | Frame{.width = kInfinity};
       },
       click,
       style);
    if (button.role == AlertRole::Cancel) {
        std::move(chain) | Shortcut{
            .key = kEscapeKey,
            .command = false,
        };
    } else if (is_default) {
        std::move(chain) | Shortcut{
            .key = kReturnKey,
            .command = false,
        };
    }
}

void alert_content(Alert const &alert) {
    std::vector<AlertButton> buttons = alert.buttons;
    if (buttons.empty()) {
        buttons.push_back({"OK"});
    }
    Column(
       {
           .spacing = 16,
           .align = Align::Start,
       },
       [=] {
           Column(
              {
                  .spacing = 6,
                  .align = Align::Start,
              },
              [=] {
                  Text(alert.title) | Font{
                      .size = 14,
                      .weight = Weight::Semibold,
                  };
                  if (!alert.message.empty()) {
                      Text(alert.message);
                  }
              });
           auto const add = [=](std::size_t i) {
               alert_button(
                  alert.open,
                  buttons[i],
                  i == 0 && buttons[i].role == AlertRole::Normal);
           };
           if (buttons.size() <= 2) {
               Row({.spacing = 8}, [=] {
                   for (std::size_t i = buttons.size(); i > 0; --i) { // the first one is on the right
                       add(i - 1);
                   }
               });
           } else {
               Column({.spacing = 8}, [=] {
                   for (std::size_t i = 0; i < buttons.size(); ++i) {
                       add(i);
                   }
               });
           }
       })
       | Padding{20}
       | Frame{.width = 280};
}

} // namespace

Chain operator|(Chain chain,
                Popover popover) {
    return present(
       std::move(chain),
       OverlayKind::Popover,
       std::move(popover.open),
       std::move(popover.content));
}
Chain operator|(Chain chain,
                Sheet sheet) {
    return present(
       std::move(chain),
       OverlayKind::Dialog,
       std::move(sheet.open),
       std::move(sheet.content));
}
Chain operator|(Chain chain,
                Alert alert) {
    State<bool> const open = alert.open;
    return present(
       std::move(chain),
       OverlayKind::Dialog,
       open,
       [alert = std::move(alert)] {
           alert_content(alert);
       });
}

} // namespace composi::ui
