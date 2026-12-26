#include "toolbar.hpp"

#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/locals.hpp"
#include "composi/ui/platform/look.hpp"
#include "composi/ui/platform/platform.hpp"
#include "composi/ui/widgets.hpp"
#include "drawn_controls.hpp"
#include "icons.hpp"

#include "composi/layout/node.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace composi::ui {

ToolbarStyle const ToolbarStyle::Plain{[](ToolbarStyleConfiguration const &configuration) {
    Chain content = configuration.has_icon ? configuration.icon()
                                                | Frame{17, 17}
                                                | Frame{30, 28}
                                           : Text(configuration.title)
                                                | MaxLines{1}
                                                | Padding{8, 5};
    Chain button = std::move(content)
                   | Background{[=] {
                         if (configuration.is_hovered || configuration.is_active) {
                             Fill(
                                RoundedRectangle{6},
                                configuration.is_hovered ? kButtonGray : kBoxGray);
                         }
                     }}
                   | fade(configuration.is_pressed, configuration.is_enabled);
    if (configuration.is_active) {
        std::move(button) | Foreground{accent_color()};
    }
}};

namespace {

Local<ToolbarStyle> const toolbar_style{ToolbarStyle::Plain}; // after the style, because it copies it

constexpr double kSpacing = 2;

/// The number of the buttons that fit, for one list of items.
struct Shown {
    std::size_t version = 0;
    std::size_t count = 0;
    bool operator==(Shown const &) const = default;
};

/// The first layout of a list shows all buttons, so each one has a known width after that.
struct Sizes {
    std::vector<std::string> titles;
    std::size_t version = 0;
    std::vector<double> widths;
    double menu = 0; // 0 before its first layout

    std::size_t fitting(std::optional<double> space) const {
        double all = -kSpacing;
        for (double const width : widths) {
            all += width + kSpacing;
        }
        if (!space || all <= *space + 0.01) {
            return widths.size();
        }
        double used = menu > 0 ? menu : std::ranges::max(widths);
        std::size_t count = 0;
        while (count < widths.size() && used + kSpacing + widths[count] <= *space + 0.01) {
            used += kSpacing + widths[count++];
        }
        return std::min(count, widths.size() - 1);
    }
    double width(std::size_t count) const {
        double all = count < widths.size() ? (menu > 0 ? menu : std::ranges::max(widths)) : -kSpacing;
        for (std::size_t i = 0; i < count; ++i) {
            all += kSpacing + widths[i];
        }
        return all;
    }
};

/// Its children are the visible buttons, then the menu if it does not show all of them, and then parts without a size.
class ToolbarElement : public Element {
public:
    std::shared_ptr<Sizes> sizes;
    std::size_t shown = 0;
    std::optional<State<Shown>> fit;

protected:
    Size pick_size(Proposal proposal) override {
        double height = 0;
        for (std::size_t i = 0; i < visible(); ++i) {
            Size const size = children()[i]->measure({});
            (i < shown ? sizes->widths[i] : sizes->menu) = size.width;
            height = std::max(height, size.height);
        }
        return {sizes->width(sizes->fitting(proposal.width)), height};
    }
    void place_children(Proposal proposal,
                        Size size) override {
        double x = 0;
        for (std::size_t i = 0; i < children().size(); ++i) {
            if (i >= visible()) {
                children()[i]->place({}, {0, 0});
                continue;
            }
            Size const own = children()[i]->measure({});
            children()[i]->place({x, (size.height - own.height) / 2}, {});
            x += own.width + kSpacing;
        }
        if (std::size_t const count = sizes->fitting(proposal.width); count != shown) {
            after_layout([state = *fit, next = Shown{sizes->version, count}] {
                state = next;
            });
        }
    }

private:
    std::size_t visible() const {
        return shown + (shown < sizes->widths.size() ? 1 : 0);
    }
};

struct ToolbarNode : LayoutNode {
    std::shared_ptr<Sizes> sizes;
    std::size_t shown;
    State<Shown> fit;
    NodeBuilder parts; // declares the children
    ToolbarNode(std::shared_ptr<Sizes> s,
                std::size_t n,
                State<Shown> f,
                NodeBuilder p)
        : sizes(std::move(s)),
          shown(n),
          fit(std::move(f)),
          parts(std::move(p)) {}
    NodeList build_content() const override {
        return parts.build();
    }
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<ToolbarElement>();
    }
    void update(Element &element) const override {
        auto &own = static_cast<ToolbarElement &>(element);
        own.sizes = sizes;
        own.shown = shown;
        own.fit.reset(); // a State has no assignment of the handle
        own.fit.emplace(fit);
    }
};

/// Draws a button with the ToolbarStyle. `press` opens the menu or runs the item.
Chain draw_item(ToolbarStyleConfiguration configuration,
                std::function<void()> const &press) {
    State pressed{false};
    State hovered{false};
    configuration.is_enabled = !is_disabled.current();
    configuration.is_pressed = *pressed && configuration.is_enabled;
    configuration.is_hovered = *hovered && configuration.is_enabled;
    return drawn_click(
              draw_control<ToolbarStyleConfiguration>(
                 toolbar_style.current(),
                 std::move(configuration)),
              press,
              pressed)
           | Hovered{hovered};
}

void item_button(ToolbarItem const &item) {
    std::string const keys = item.shortcut ? " (" + shortcut_label(*item.shortcut) + ")" : "";
    Chain button = component([=] {
                       draw_item(
                          {
                              .title = item.title,
                              .icon = [=] {
                                  return Image(item.icon, Fit::Contain);
                              },
                              .has_icon = !item.icon.empty(),
                              .is_active = item.active,
                          },
                          item.action)
                          | Accessibility{
                              .role = Role::Button,
                              .label = item.title,
                              .selected = item.active ? std::optional(true) : std::nullopt,
                          }
                          | Tooltip{item.title + keys};
                   })
                   | Disabled{item.disabled};
    if (item.shortcut) {
        std::move(button) | Shortcut{*item.shortcut};
    }
}

void more_button(std::vector<ToolbarItem> const &items) {
    component([=] {
        State open{false};
        Chain button = draw_item(
                          {
                              .title = "More",
                              .icon = [] {
                                  return icon(Icon::More, 17);
                              },
                              .has_icon = true,
                          },
                          [=] {
                              open = true;
                          })
                       | Accessibility{
                           .role = Role::MenuButton,
                           .label = "More",
                           .expanded = *open,
                       }
                       | Tooltip{"More"};
        menu_below(
           std::move(button),
           open,
           [=] {
               for (ToolbarItem const &item : items) {
                   MenuItem(
                      item.title,
                      item.action,
                      {
                          .shortcut = item.shortcut,
                          .checked = item.active,
                          .disabled = item.disabled,
                      });
               }
           });
    });
}

} // namespace

Chain operator|(Chain chain,
                ToolbarStyle style) {
    return wrap_locals(std::move(chain), {toolbar_style.with(std::move(style))});
}

Chain toolbar_items(std::vector<ToolbarItem> items) {
    return component([items = std::move(items)] {
        if (items.empty()) {
            return;
        }
        auto const sizes = remember([] {
            return std::make_shared<Sizes>();
        });
        State fit{Shown{}};
        std::vector<std::string> titles;
        std::ranges::transform(
           items,
           std::back_inserter(titles),
           &ToolbarItem::title);
        if (titles != sizes->titles) {
            *sizes = {
                .titles = titles,
                .version = sizes->version + 1,
                .widths = std::vector<double>(items.size()),
                .menu = sizes->menu,
            };
        }
        std::size_t const shown = (*fit).version == sizes->version ? std::min((*fit).count, items.size()) : items.size();

        // A key keeps the hover and the press at their item when another item appears before it.
        auto const keyed = [](std::string const &name, std::function<void()> const &draw) {
            NodePtr node = Box([=] {
                               draw();
                           }).release();
            node->key = std::hash<std::string>{}(name);
            BuildContext::emit(std::move(node));
        };
        BuildContext::emit(std::make_shared<ToolbarNode>(
           sizes,
           shown,
           fit,
           [=] {
               for (std::size_t i = 0; i < shown; ++i) {
                   keyed(items[i].title, [item = items[i]] {
                       item_button(item);
                   });
               }
               if (shown == items.size()) {
                   return;
               }
               std::vector<ToolbarItem> const rest(
                  items.begin() + static_cast<std::ptrdiff_t>(shown),
                  items.end());
               keyed("… menu", [=] {
                   more_button(rest);
               });
               for (ToolbarItem const &item : rest) {
                   if (item.shortcut) { // a menu listens to no key while it is closed
                       keyed(item.title + " key", [=] {
                           Box([] {})
                              | OnClick{item.action}
                              | Accessibility{.hidden = true}
                              | Shortcut{*item.shortcut}
                              | Disabled{item.disabled};
                       });
                   }
               }
           }));
    });
}

} // namespace composi::ui
