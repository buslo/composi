// The menus in a window. MenuBar is in the platform package, because macOS shows it outside of the windows.
#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/look.hpp"
#include "composi/ui/platform/menu_bar.hpp"
#include "composi/ui/platform/menu_entries.hpp"
#include "composi/ui/platform/overlay.hpp"
#include "composi/ui/platform/platform.hpp"
#include "composi/ui/platform/secondary_click.hpp"
#include "drawn_controls.hpp"
#include "icons.hpp"

#include "composi/composition/build_context.hpp"
#include "composi/layout/node.hpp"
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

using Index = std::optional<std::size_t>;

void menu_panel(NodeBuilder const &content,
                std::function<void()> const &close,
                std::function<void()> const &back);

/// The next entry that the user can choose, in one direction. It goes around at the end.
Index next_entry(Entries const &entries,
                 Index from,
                 bool down) {
    std::size_t const count = entries.size();
    std::size_t i = from.value_or(down ? count - 1 : 0);
    for (std::size_t n = 0; n < count; ++n) {
        i = (i + (down ? 1 : count - 1)) % count;
        if (entries[i]->can_choose()) {
            return i;
        }
    }
    return std::nullopt;
}

/// Always takes the width that its content likes, so that a Row does not break a short text such as "Ctrl+S".
class IdealWidthElement : public layout::WrapperElement {
protected:
    Size pick_size(Proposal proposal) override {
        return children()[0]->measure({std::nullopt, proposal.height});
    }
    void place_children(Proposal proposal,
                        Size) override {
        children()[0]->place({}, {std::nullopt, proposal.height});
    }
};
struct IdealWidthNode : layout::WrapperNode {
    using WrapperNode::WrapperNode;
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<IdealWidthElement>();
    }
};

struct MenuState {
    State<Index> highlighted; // from the pointer or from the arrow keys
    State<Index> hovered;     // from the pointer only
    State<Index> submenu;     // the one that is open
};

/// The pointer moves the highlight only when it enters or leaves a row. Until then, the arrow keys keep it.
Hovered follow_pointer(MenuState const &state,
                       std::size_t i) {
    Hovered hovered(state.hovered, i);
    hovered.write = [state, i](bool on) {
        if (on) {
            state.hovered = i;
            state.highlighted = i;
            return;
        }
        if (*state.hovered == Index(i)) {
            state.hovered = std::nullopt;
        }
        if (*state.highlighted == Index(i)) {
            state.highlighted = std::nullopt;
        }
    };
    return hovered;
}

void menu_row(EntryNode const &entry,
              std::size_t i,
              bool has_checks,
              MenuState const &state,
              std::function<void()> const &choose,
              std::function<void()> const &close) {
    bool const lit = entry.can_choose() && (*state.highlighted == Index(i) || *state.submenu == Index(i));
    auto const row = [=] {
        if (has_checks) {
            Box([=] {
                if (entry.options.checked) {
                    icon(Icon::Check) | Accessibility{.label = "✓"};
                }
            }) | Frame{.width = 14};
        }
        Text(entry.title) | MaxLines{1};
        Spacer();
        if (entry.kind == EntryNode::Kind::SubMenu) {
            Chevron(Direction::Right) | Padding{12, 0, 0, 0};
        } else if (entry.options.shortcut) {
            Chain label = Text(shortcut_label(*entry.options.shortcut))
                          | Foreground{lit ? kWhite : kTextGray}
                          | Padding{
                              16,
                              0,
                              0,
                              0,
                          };
            BuildContext::emit(std::make_shared<IdealWidthNode>(std::move(label).release()));
        }
    };
    auto const colored = [=] {
        if (lit) {
            return Row({.spacing = 4}, row) | Foreground{kWhite};
        }
        return Row({.spacing = 4}, row);
    };
    Chain chain = colored()
                  | Padding{8, 4}
                  | Background{[=] {
                        if (lit) {
                            Fill(RoundedRectangle{5}, accent_color());
                        }
                    }}
                  | OnClick{choose}
                  | Accessibility{
                      .role = Role::MenuItem,
                      .label = entry.title,
                      .value = entry.options.checked ? "✓" : "",
                      .hint = entry.options.shortcut ? shortcut_label(*entry.options.shortcut) : "",
                      .selected = lit,
                      .expanded = entry.kind == EntryNode::Kind::SubMenu ? std::optional(*state.submenu == Index(i)) : std::nullopt,
                  }
                  | follow_pointer(state, i)
                  | Disabled{!entry.can_choose()};
    if (entry.kind == EntryNode::Kind::SubMenu) {
        State<Index> const submenu = state.submenu;
        present(
           std::move(chain),
           OverlayKind::SubMenu,
           StateFlag(submenu, i),
           [=, content = entry.content] {
               menu_panel(
                  content,
                  close,
                  [=] {
                      submenu = std::nullopt;
                  });
           });
    }
}

/// The content of the overlay. `close` closes the whole menu, and `back` closes only this level.
void menu_panel(NodeBuilder const &content,
                std::function<void()> const &close,
                std::function<void()> const &back) {
    Entries const entries = menu_entries(content);
    auto const checked = std::ranges::find_if(entries, [](auto const &entry) {
        return entry->options.checked;
    });
    bool const has_checks = checked != entries.end();
    MenuState const state{
        .highlighted = State<Index>(has_checks ? Index(static_cast<std::size_t>(checked - entries.begin())) : std::nullopt),
        .hovered = State<Index>(std::nullopt),
        .submenu = State<Index>(std::nullopt),
    };
    auto const choose = [=](std::size_t i) {
        if (entries[i]->kind == EntryNode::Kind::SubMenu) {
            state.submenu = i;
            return;
        }
        close();
        if (entries[i]->action) {
            entries[i]->action();
        }
    };
    // The scroll is as high as its content, or as high as the screen if that is smaller.
    Scroll([=] {
        for (std::size_t i = 0; i < entries.size(); ++i) {
            if (entries[i]->kind == EntryNode::Kind::Divider) {
                Divider() | Padding{8, 4};
            } else {
                component([=] {
                    menu_row(
                       *entries[i],
                       i,
                       has_checks,
                       state,
                       [=] {
                           choose(i);
                       },
                       close);
                });
            }
        }
    }) | Padding{4}
       | OnKey{[=](KeyPress const &press) {
             Index const at = *state.highlighted;
             bool const valid = at && *at < entries.size() && entries[*at]->can_choose();
             if (press.key == kDownKey || press.key == kUpKey) {
                 if (!entries.empty()) {
                     state.highlighted = next_entry(
                        entries,
                        at && *at < entries.size() ? at : std::nullopt,
                        press.key == kDownKey);
                 }
             } else if ((press.key == kReturnKey || press.key == kSpaceKey) && valid) {
                 choose(*at);
             } else if (press.key == kRightKey && valid && entries[*at]->kind == EntryNode::Kind::SubMenu) {
                 choose(*at);
             } else if (press.key == kLeftKey && back) {
                 back();
             } else {
                 return false;
             }
             return true;
         }};
}

/// Opens a menu on a click on a button. `face` is the content of the button, and `value` returns the choice of a Picker.
Chain menu_button(NodeBuilder face,
                  NodeBuilder content,
                  std::function<std::string()> value = {}) {
    return component([=] {
        State<bool> const open{false};
        Chain button = button_around(
                          [=] {
                              return Row({.spacing = 6}, face);
                          },
                          [=] {
                              open = true;
                          },
                          ButtonStyle::Normal)
                       | Accessibility{
                           .role = Role::MenuButton,
                           .value = value ? value() : "",
                           .expanded = *open,
                       };
        menu_below(
           std::move(button),
           open,
           content);
    });
}

} // namespace

Chain menu_below(Chain button,
                 State<bool> open,
                 NodeBuilder content) {
    return present(
       std::move(button),
       OverlayKind::Menu,
       open,
       [=] {
           menu_panel(
              content,
              [=] {
                  open = false;
              },
              {});
       });
}

Chain Menu(std::string label,
           NodeBuilder content) {
    return menu_button(
       [label = std::move(label)] {
           Text(label);
           Chevron(Direction::Down);
       },
       std::move(content));
}

Chain menu_title(std::string title,
                 NodeBuilder content) {
    return component([=] {
        State<bool> const open{false};
        State<bool> const hovered{false};
        Chain label = Text(title)
                      | Padding{8, 4}
                      | Background{[=] {
                            if (*open || *hovered) {
                                Fill(RoundedRectangle{5}, kButtonGray);
                            }
                        }}
                      | Hovered{hovered}
                      | OnClick{[=] {
                            open = true;
                        }}
                      | Accessibility{
                          .role = Role::MenuButton,
                          .expanded = *open,
                      };
        menu_below(
           std::move(label),
           open,
           content);
    });
}

Chain picker_menu(std::vector<std::string> labels,
                  std::function<Index()> selected,
                  std::function<void(std::size_t)> select) {
    return menu_button(
       [=] {
           Index const current = selected();
           // All the labels are there, so that the button has the same width for each choice.
           Box({Align::Start, Align::Center}, [=] {
               for (std::size_t i = 0; i < labels.size(); ++i) {
                   if (current == Index(i)) {
                       Text(labels[i]) | MaxLines{1};
                   } else {
                       Text(labels[i])
                          | MaxLines{1}
                          | Foreground{{0, 0, 0, 0}};
                   }
               }
           });
           Column({.spacing = 1}, [] {
               Chevron(Direction::Up);
               Chevron(Direction::Down);
           });
       },
       [=] {
           Index const current = selected();
           for (std::size_t i = 0; i < labels.size(); ++i) {
               MenuItem(
                  labels[i],
                  [=] {
                      select(i);
                  },
                  {.checked = current == Index(i)});
           }
       },
       [=] {
           Index const current = selected();
           return current && *current < labels.size() ? labels[*current] : std::string();
       });
}

Chain operator|(Chain chain,
                ContextMenu menu) {
    return component_around(
       std::move(chain),
       [content = std::move(menu.content)](NodePtr const &wrapped) {
           State<bool> const open{false};
           State<layout::Point> const at{layout::Point{}};
           Chain target = Chain{wrapped} | SecondaryClick{[=](layout::Point point) {
                              at = point;
                              open = true;
                          }};
           present(
              std::move(target),
              OverlayKind::Menu,
              open,
              [=] {
                  menu_panel(
                     content,
                     [=] {
                         open = false;
                     },
                     {});
              },
              [=] {
                  return std::optional(*at);
              });
       });
}

} // namespace composi::ui
