// Link and DatePicker. The other controls are the same on each platform, and `ui` draws them.
#include "composi/ui/controls.hpp"

#include "local_time.hpp"
#include "win32.hpp"

#include "composi/composition/component.hpp"
#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/look.hpp"
#include "composi/ui/platform/overlay.hpp"
#include "composi/ui/platform/platform.hpp"
#include "composi/ui/widgets.hpp"

#include <shellapi.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <utility>

namespace composi::ui {
namespace {

using Date = std::chrono::sys_seconds;
using Days = std::chrono::sys_days; // a day in the local time

constexpr Color kLink{0.2, 0.5, 0.95};
constexpr double kCell = 30;

Days day_of(SYSTEMTIME const &local) {
    return std::chrono::year(local.wYear) / std::chrono::month(local.wMonth) / std::chrono::day(local.wDay);
}

/// The same time on another day.
Date on_day(Date date, Days day) {
    SYSTEMTIME local = to_local(date);
    std::chrono::year_month_day const parts(day);
    local.wYear = static_cast<WORD>(static_cast<int>(parts.year()));
    local.wMonth = static_cast<WORD>(static_cast<unsigned>(parts.month()));
    local.wDay = static_cast<WORD>(static_cast<unsigned>(parts.day()));
    return from_local(local);
}

std::string format_date(SYSTEMTIME const &local, DWORD flags, wchar_t const *picture = nullptr) {
    std::array<wchar_t, 128> text{};
    GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, flags, &local, picture, text.data(), static_cast<int>(text.size()), nullptr);
    return narrow(text.data());
}

std::string format(Date date, DateParts parts) {
    SYSTEMTIME const local = to_local(date);
    std::string text = parts != DateParts::Time ? format_date(local, DATE_SHORTDATE) : "";
    if (parts != DateParts::Date) {
        std::array<wchar_t, 64> time{};
        GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &local, nullptr, time.data(), static_cast<int>(time.size()));
        text += (text.empty() ? "" : "  ") + narrow(time.data());
    }
    return text;
}

/// 0 for a week that starts on Monday, and 6 for Sunday.
unsigned first_day_of_week() {
    DWORD value = 0;
    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IFIRSTDAYOFWEEK | LOCALE_RETURN_NUMBER, reinterpret_cast<wchar_t *>(&value), sizeof value / sizeof(wchar_t));
    return value;
}

std::string day_name(unsigned from_monday) {
    std::array<wchar_t, 32> text{};
    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SSHORTESTDAYNAME1 + from_monday, text.data(), static_cast<int>(text.size()));
    return narrow(text.data());
}

struct Editor {
    State<Date> date;
    DatePickerOptions options;

    void write(Date next) const {
        next = options.max ? std::min(next, *options.max) : next;
        date = options.min ? std::max(next, *options.min) : next;
    }
    bool allows(Days day) const {
        return (!options.min || day >= day_of(to_local(*options.min))) && (!options.max || day <= day_of(to_local(*options.max)));
    }
};

void day_cell(Editor const &editor, Days day, bool in_month, bool selected) {
    component([=] {
        State<bool> const hovered{false};
        SYSTEMTIME local{};
        std::chrono::year_month_day const parts(day);
        local.wYear = static_cast<WORD>(static_cast<int>(parts.year()));
        local.wMonth = static_cast<WORD>(static_cast<unsigned>(parts.month()));
        local.wDay = static_cast<WORD>(static_cast<unsigned>(parts.day()));
        bool const lit = *hovered;
        Chain number = Text(std::to_string(local.wDay)) | Frame{.width = kCell, .height = kCell} | Background{[=] {
                           if (selected || lit) {
                               Fill(Circle{}, selected ? accent_color() : kButtonGray);
                           }
                       }};
        auto const colored = [&]() -> Chain {
            if (selected || !in_month) {
                return std::move(number) | Foreground{selected ? kWhite : kTextGray};
            }
            return std::move(number);
        };
        colored() | Hovered{hovered} | OnClick{[=] { editor.write(on_day(editor.date.peek(), day)); }} |
            Accessibility{.role = Role::Button, .label = format_date(local, DATE_LONGDATE), .selected = selected} | Disabled{!editor.allows(day)};
    });
}

void calendar(Editor const &editor) {
    Days const selected = day_of(to_local(*editor.date));
    State<Days> const shown{selected}; // a day of the visible month
    std::chrono::year_month_day const now(*shown);
    std::chrono::year_month const month = now.year() / now.month();
    auto const go = [=](int months) { shown = Days((month + std::chrono::months(months)) / std::chrono::day(1)); };
    Column({.spacing = 4}, [=] {
        Row({.spacing = 6}, [=] {
            SYSTEMTIME title{};
            title.wYear = static_cast<WORD>(static_cast<int>(month.year()));
            title.wMonth = static_cast<WORD>(static_cast<unsigned>(month.month()));
            title.wDay = 1;
            Text(format_date(title, DATE_YEARMONTH)) | Font{.weight = Weight::Semibold};
            Spacer();
            Button("‹", [=] { go(-1); }) | Accessibility{.label = "Previous month"};
            Button("›", [=] { go(1); }) | Accessibility{.label = "Next month"};
        }) | Frame{.width = 7 * kCell};
        unsigned const first = first_day_of_week();
        Row({.spacing = 0}, [=] {
            for (unsigned i = 0; i < 7; ++i) {
                Text(day_name((first + i) % 7)) | Foreground{kTextGray} | Font{.size = 11} | Frame{.width = kCell, .height = 20};
            }
        });
        Days const start(month / std::chrono::day(1));
        unsigned const weekday = std::chrono::weekday(start).iso_encoding() - 1; // 0 is Monday
        Days const top = start - std::chrono::days((weekday + 7 - first) % 7);
        for (int week = 0; week < 6; ++week) {
            Row({.spacing = 0}, [=] {
                for (int i = 0; i < 7; ++i) {
                    Days const day = top + std::chrono::days(7 * week + i);
                    day_cell(editor, day, std::chrono::year_month_day(day).month() == month.month(), day == selected);
                }
            });
        }
    }) | OnKey{[=](KeyPress const &press) {
        int const days = press.key == kLeftKey ? -1 : press.key == kRightKey ? 1 : press.key == kUpKey ? -7 : press.key == kDownKey ? 7 : 0;
        if (days == 0) {
            return false;
        }
        Date const next = on_day(editor.date.peek(), day_of(to_local(editor.date.peek())) + std::chrono::days(days));
        editor.write(next);
        shown = day_of(to_local(editor.date.peek()));
        return true;
    }};
}

void time_part(Editor const &editor, std::string label, std::chrono::seconds step, int value) {
    Text(std::move(label)) | Foreground{kTextGray};
    Button("−", [=] { editor.write(editor.date.peek() - step); }) | Accessibility{.label = "Less"};
    Text((value < 10 ? "0" : "") + std::to_string(value)) | Frame{.width = 20};
    Button("+", [=] { editor.write(editor.date.peek() + step); }) | Accessibility{.label = "More"};
}

} // namespace

SYSTEMTIME to_local(std::chrono::sys_seconds date) {
    // A FILETIME counts steps of 100 ns from the year 1601.
    ULARGE_INTEGER ticks;
    ticks.QuadPart = static_cast<ULONGLONG>((date.time_since_epoch().count() + 11644473600LL) * 10000000LL);
    FILETIME const file{ticks.LowPart, ticks.HighPart};
    SYSTEMTIME utc{};
    SYSTEMTIME local{};
    FileTimeToSystemTime(&file, &utc);
    SystemTimeToTzSpecificLocalTimeEx(nullptr, &utc, &local);
    return local;
}

std::chrono::sys_seconds from_local(SYSTEMTIME const &local) {
    SYSTEMTIME utc{};
    FILETIME file{};
    TzSpecificLocalTimeToSystemTimeEx(nullptr, &local, &utc);
    SystemTimeToFileTime(&utc, &file);
    ULARGE_INTEGER const ticks{{file.dwLowDateTime, file.dwHighDateTime}};
    return Date(std::chrono::seconds(static_cast<long long>(ticks.QuadPart / 10000000ULL) - 11644473600LL));
}

Chain Link(std::string label, std::string url) {
    auto const open = [=] {
        // The shell can start any program, so only an address with a scheme goes there.
        std::wstring const address = wide(url);
        bool const is_url = url.find(':') != std::string::npos && url.find(':') > 1 && url.find_first_of("\\ ") == std::string::npos;
        if (!is_url || reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", address.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) <= 32) {
            OutputDebugStringW((L"composi: cannot open the URL: " + address + L"\n").c_str());
        }
    };
    return Text(std::move(label)) | Foreground{kLink} | OnClick{open} | Accessibility{.role = Role::Link} | Cursor{CursorShape::Hand};
}

/// Windows has no date picker without its own window, so this is a button that opens a calendar.
Chain DatePicker(State<Date> date, DatePickerOptions options) {
    return component([=] {
        State<bool> const open{false};
        std::string const text = format(*date, options.parts);
        Chain button = button_around([=] { return Text(text) | MaxLines{1}; }, [=] { open = true; }, {}) |
                       Accessibility{.role = Role::MenuButton, .value = text, .expanded = *open};
        present(std::move(button), OverlayKind::Popover, open, [=] {
            Editor const editor{date, options};
            Column({.spacing = 10}, [=] {
                if (options.parts != DateParts::Time) {
                    component([=] { calendar(editor); });
                }
                if (options.parts != DateParts::Date) {
                    component([=] {
                        SYSTEMTIME const local = to_local(*date);
                        Row({.spacing = 6}, [=] {
                            time_part(editor, "h", std::chrono::hours(1), local.wHour);
                            time_part(editor, "min", std::chrono::minutes(1), local.wMinute);
                        });
                    });
                }
            }) | Padding{12};
        });
    });
}

} // namespace composi::ui
