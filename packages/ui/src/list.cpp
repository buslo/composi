#include "composi/ui/list.hpp"

#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/locals.hpp"
#include "composi/ui/platform/look.hpp"
#include "composi/ui/platform/platform.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/reactive/remember.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>
#include <numeric>
#include <optional>
#include <utility>
#include <vector>

namespace composi::ui {

ListStyle const ListStyle::Plain{[](ListStyleConfiguration const &configuration) {
    bool const strong = configuration.is_selected && configuration.is_focused;
    Chain row = configuration.row()
                | Frame{
                    .width = kInfinity,
                    .align = {Align::Start, Align::Center},
                }
                | Padding{10, 6}
                | Background{[=] {
                      if (configuration.is_selected || configuration.is_hovered) {
                          Fill(
                             RoundedRectangle{6},
                             strong ? accent_color() : configuration.is_selected ? kButtonGray
                                                                                 : kBoxGray);
                      }
                  }}
                | fade(false, configuration.is_enabled);
    if (strong) {
        std::move(row) | Foreground{kWhite};
    }
}};

namespace {

Local<ListStyle> const list_style{ListStyle::Plain}; // after the style, because it copies it

using Places = std::vector<std::size_t>;

constexpr std::size_t kFooterKey = std::numeric_limits<std::size_t>::max();

/// The rows that the next key starts from, by their keys, because a row can move.
struct LastRows {
    std::optional<std::size_t> last;   // the one that the user selected last
    std::optional<std::size_t> anchor; // the other end of a range with shift
    bool waits = false;                // the release selects only the row of the press
};

/// The events of a List.
struct Selector {
    std::shared_ptr<detail::ListData const> data;
    std::shared_ptr<LastRows> rows;
    State<layout::RevealItem> reveal;

    /// The place of a key that is one of the selected rows, or nothing.
    std::optional<std::size_t> find(std::optional<std::size_t> key,
                                    Places const &selected) const {
        auto const it = std::ranges::find_if(selected, [&](std::size_t i) {
            return key == data->keys[i];
        });
        return it != selected.end() ? std::optional(*it) : std::nullopt;
    }
    std::optional<std::size_t> last(Places const &selected) const {
        auto const found = find(rows->last, selected);
        return found || selected.empty() ? found : std::optional(selected.front()); // the app selected another row
    }

    void select_only(std::size_t i) const {
        *rows = {
            .last = data->keys[i],
            .anchor = data->keys[i],
        };
        data->select({i});
    }
    void select_to(std::size_t i) const {
        Places const selected = data->selected();
        std::size_t const from = find(rows->anchor, selected).value_or(last(selected).value_or(i));
        Places range(std::max(from, i) - std::min(from, i) + 1);
        std::iota(
           range.begin(),
           range.end(),
           std::min(from, i));
        *rows = {
            .last = data->keys[i],
            .anchor = data->keys[from],
        };
        data->select(range);
    }
    void toggle(std::size_t i) const {
        Places selected = data->selected();
        auto const at = std::ranges::lower_bound(selected, i);
        if (at != selected.end() && *at == i) {
            selected.erase(at);
        } else {
            selected.insert(at, i);
        }
        *rows = {
            .last = data->keys[i],
            .anchor = data->keys[i],
        };
        data->select(selected);
    }

    /// A Draggable that starts takes the rest of the press, so its End does not come here.
    void drag(std::size_t i,
              Drag const &drag) const {
        if (drag.phase == DragPhase::Begin) {
            press(i, drag);
        } else if (drag.phase == DragPhase::End && std::exchange(rows->waits, false)) {
            select_only(i);
        }
    }
    void press(std::size_t i,
               Drag const &drag) const {
        rows->waits = false;
        if (data->is_multiple && drag.command) {
            toggle(i);
        } else if (data->is_multiple && drag.shift) {
            select_to(i);
        } else if (drag.clicks == 2 && data->open) {
            data->open(i); // the first click selected it
        } else if (Places const selected = data->selected(); selected.size() > 1 && std::ranges::binary_search(selected, i)) {
            rows->waits = true;
        } else {
            select_only(i);
        }
    }

    bool key(KeyPress const &press) const {
        std::size_t const count = data->keys.size();
        if (count == 0 || press.option || press.control) {
            return false;
        }
        if (press.command) {
            if (press.key != "a" || press.shift || !data->is_multiple) {
                return false;
            }
            Places all(count);
            std::iota(
               all.begin(),
               all.end(),
               std::size_t{0});
            data->select(all);
            return true;
        }
        auto const now = last(data->selected());
        if (press.key == kReturnKey && data->open && now) {
            data->open(*now);
            return true;
        }
        std::size_t next = 0;
        if (press.key == kDownKey) {
            next = now ? std::min(*now + 1, count - 1) : 0;
        } else if (press.key == kUpKey) {
            next = now ? *now - std::min<std::size_t>(*now, 1) : count - 1;
        } else if (press.key == kEndKey) {
            next = count - 1;
        } else if (press.key != kHomeKey) {
            return false;
        }
        if (press.shift && data->is_multiple) {
            select_to(next);
        } else if (now != next || data->selected().size() != 1) {
            select_only(next);
        }
        reveal = layout::RevealItem{data->keys[next], reveal.peek().version + 1};
        return true;
    }
};

} // namespace

Chain operator|(Chain chain,
                ListStyle style) {
    return wrap_locals(std::move(chain), {list_style.with(std::move(style))});
}

Chain detail::list(ListData data) {
    return component([shared = std::make_shared<ListData const>(std::move(data))] {
        bool const is_enabled = !is_disabled.current();
        ListStyle const style = list_style.current();
        State focused{false};
        State reveal{layout::RevealItem{}};
        Selector const selector{
            shared,
            remember([] {
                return std::make_shared<LastRows>();
            }),
            reveal,
        };
        auto const selected = std::make_shared<Places const>(shared->selected());
        bool const has_focus = *focused;

        Scroll([=] {
            LazyColumn(
               shared->keys.size() + (shared->footer ? 1 : 0),
               [=](std::size_t i) {
                   return i < shared->keys.size() ? shared->keys[i] : kFooterKey;
               },
               [=](std::size_t i) {
                   if (i == shared->keys.size()) {
                       Box(shared->footer) | Frame{.width = kInfinity};
                       return;
                   }
                   component([=] {
                       State hovered{false};
                       bool const is_selected = std::ranges::binary_search(*selected, i);
                       ListStyleConfiguration configuration{
                           .row = [=] {
                               return Box([=] {
                                   shared->row(i);
                               });
                           },
                           .is_selected = is_selected,
                           .is_hovered = *hovered,
                           .is_focused = has_focus,
                           .is_enabled = is_enabled,
                       };
                       Chain row = (shared->draw ? shared->draw(i, std::move(configuration)) : draw_control<ListStyleConfiguration>(style, std::move(configuration)))
                                   | Frame{.width = kInfinity};
                       (shared->around ? shared->around(i, std::move(row)) : std::move(row))
                          | OnDrag{[=](Drag const &drag) {
                                selector.drag(i, drag);
                            }}
                          | Hovered{hovered}
                          | Accessibility{
                              .role = Role::ListItem,
                              .selected = is_selected,
                              .on_press = [=] {
                                  selector.select_only(i);
                              },
                          };
                   });
               },
               {.spacing = shared->spacing},
               *reveal)
               | shared->padding;
        })
           | OnKey{[=](KeyPress const &press) {
                 return selector.key(press);
             }}
           | Focused{focused};
    });
}

} // namespace composi::ui
