// DatePicker: a button that opens a calendar, from our own elements only. See calendar.hpp for the part of the system.
#include "composi/ui/platform/calendar.hpp"
#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/look.hpp"
#include "composi/ui/platform/overlay.hpp"
#include "composi/ui/platform/platform.hpp"
#include "icons.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"
#include "composi/ui/widgets.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <functional>
#include <string>
#include <utility>

namespace composi::ui {
namespace {

using Date = std::chrono::sys_seconds;
using Day = std::chrono::local_days;

constexpr double kCell = 30;

Day day_of(Date date) {
    return std::chrono::floor<std::chrono::days>(to_local(date));
}

/// The same time on another day.
Date on_day(Date date,
            Day day) {
    return from_local(day + (to_local(date) - day_of(date)));
}

struct Editor {
    State<Date> date;
    DatePickerOptions options;

    void write(Date next) const {
        next = options.max ? std::min(next, *options.max) : next;
        date = options.min ? std::max(next, *options.min) : next;
    }
    bool allows(Day day) const {
        return (!options.min || day >= day_of(*options.min)) && (!options.max || day <= day_of(*options.max));
    }
};

void day_cell(Editor const &editor,
              Day day,
              bool in_month,
              bool selected) {
    component([=] {
        State<bool> const hovered{false};
        bool const lit = *hovered;
        unsigned const number = static_cast<unsigned>(std::chrono::year_month_day(day).day());
        Chain cell = Text(std::to_string(number))
                     | Frame{
                         .width = kCell,
                         .height = kCell,
                     }
                     | Background{[=] {
                           if (selected || lit) {
                               Fill(Circle{}, selected ? accent_color() : kButtonGray);
                           }
                       }};
        Chain colored = selected || !in_month ? std::move(cell) | Foreground{selected ? kWhite : kTextGray} : std::move(cell);
        std::move(colored)
           | Hovered{hovered}
           | OnClick{[=] {
                 editor.write(on_day(editor.date.peek(), day));
             }}
           | Accessibility{
               .role = Role::Button,
               .label = day_label(day),
               .selected = selected,
           }
           | Disabled{!editor.allows(day)};
    });
}

void icon_button(Icon shape,
                 std::string label,
                 std::function<void()> action) {
    Button(
       [=] {
           icon(shape);
       },
       std::move(action))
       | Accessibility{.label = std::move(label)};
}

void calendar(Editor const &editor) {
    using namespace std::chrono;
    Day const selected = day_of(*editor.date);
    State<Day> const shown{selected}; // a day of the visible month
    year_month_day const now(*shown);
    year_month const month = now.year() / now.month();
    auto const go = [=](int count) {
        shown = Day((month + months(count)) / 1);
    };
    Column({.spacing = 4}, [=] {
        Row({.spacing = 6}, [=] {
            Text(month_label(month)) | Font{.weight = Weight::Semibold};
            Spacer();
            icon_button(
               Icon::ChevronLeft,
               "Previous month",
               [=] {
                   go(-1);
               });
            icon_button(
               Icon::ChevronRight,
               "Next month",
               [=] {
                   go(1);
               });
        }) | Frame{.width = 7 * kCell};
        unsigned const first = first_weekday();
        Row({.spacing = 0}, [=] {
            for (unsigned i = 0; i < 7; ++i) {
                Text(weekday_label((first + i) % 7))
                   | Foreground{kTextGray}
                   | Font{.size = 11}
                   | Frame{
                       .width = kCell,
                       .height = 20,
                   };
            }
        });
        Day const start(month / 1);
        unsigned const from_monday = weekday(start).iso_encoding() - 1;
        Day const top = start - days((from_monday + 7 - first) % 7);
        for (int week = 0; week < 6; ++week) {
            Row({.spacing = 0}, [=] {
                for (int i = 0; i < 7; ++i) {
                    Day const day = top + days(7 * week + i);
                    day_cell(
                       editor,
                       day,
                       year_month_day(day).month() == month.month(),
                       day == selected);
                }
            });
        }
    }) | OnKey{[=](KeyPress const &press) {
        int const step = press.key == kLeftKey ? -1 : press.key == kRightKey ? 1
                                                   : press.key == kUpKey     ? -7
                                                   : press.key == kDownKey   ? 7
                                                                             : 0;
        if (step == 0) {
            return false;
        }
        editor.write(on_day(editor.date.peek(), day_of(editor.date.peek()) + days(step)));
        shown = day_of(editor.date.peek());
        return true;
    }};
}

void time_part(Editor const &editor,
               std::string label,
               std::chrono::seconds step,
               long long value) {
    Text(std::move(label)) | Foreground{kTextGray};
    icon_button(
       Icon::Minus,
       "Less",
       [=] {
           editor.write(editor.date.peek() - step);
       });
    Text(std::format("{:02}", value)) | Frame{.width = 20};
    icon_button(
       Icon::Plus,
       "More",
       [=] {
           editor.write(editor.date.peek() + step);
       });
}

} // namespace

Chain DatePicker(State<Date> date,
                 DatePickerOptions options) {
    return component([=] {
        State<bool> const open{false};
        std::string const text = date_label(to_local(*date), options.parts);
        auto const face = [=] {
            return Row({.spacing = 6}, [=] {
                icon(options.parts == DateParts::Time ? Icon::Clock : Icon::Calendar);
                Text(text) | MaxLines{1};
            });
        };
        Chain button = button_around(
                          face,
                          [=] {
                              open = true;
                          },
                          {})
                       | Accessibility{
                           .role = Role::MenuButton,
                           .value = text,
                           .expanded = *open,
                       };
        present(
           std::move(button),
           OverlayKind::Popover,
           open,
           [=] {
               Editor const editor{date, options};
               Column({.spacing = 10}, [=] {
                   if (options.parts != DateParts::Time) {
                       component([=] {
                           calendar(editor);
                       });
                   }
                   if (options.parts != DateParts::Date) {
                       component([=] {
                           std::chrono::hh_mm_ss const time(to_local(*date) - day_of(*date));
                           Row({.spacing = 6}, [=] {
                               time_part(
                                  editor,
                                  "h",
                                  std::chrono::hours(1),
                                  time.hours().count());
                               time_part(
                                  editor,
                                  "min",
                                  std::chrono::minutes(1),
                                  time.minutes().count());
                           });
                       });
                   }
               }) | Padding{12};
           },
           {},
           false);
    });
}

} // namespace composi::ui
