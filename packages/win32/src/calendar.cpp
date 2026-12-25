#include "composi/ui/platform/calendar.hpp"

#include "win32.hpp"

#include <array>
#include <chrono>
#include <string>

namespace composi::ui {
namespace {

using namespace std::chrono;

constexpr long long kTicks = 10'000'000;         // a FILETIME counts steps of 100 ns
constexpr long long kUnixStart = 11'644'473'600; // in seconds from the year 1601

/// The date and the time of a clock, without a time zone.
SYSTEMTIME split(seconds since_1970) {
    ULARGE_INTEGER ticks;
    ticks.QuadPart = static_cast<ULONGLONG>((since_1970.count() + kUnixStart) * kTicks);
    FILETIME const file{ticks.LowPart, ticks.HighPart};
    SYSTEMTIME parts{};
    FileTimeToSystemTime(&file, &parts);
    return parts;
}

seconds join(SYSTEMTIME const &parts) {
    FILETIME file{};
    SystemTimeToFileTime(&parts, &file);
    ULARGE_INTEGER ticks;
    ticks.LowPart = file.dwLowDateTime;
    ticks.HighPart = file.dwHighDateTime;
    return seconds(static_cast<long long>(ticks.QuadPart) / kTicks - kUnixStart);
}

std::string format_date(local_seconds local,
                        DWORD flags) {
    SYSTEMTIME const parts = split(local.time_since_epoch());
    std::array<wchar_t, 128> text{};
    GetDateFormatEx(
       LOCALE_NAME_USER_DEFAULT,
       flags,
       &parts,
       nullptr,
       text.data(),
       static_cast<int>(text.size()),
       nullptr);
    return narrow(text.data());
}

} // namespace

local_seconds to_local(sys_seconds date) {
    SYSTEMTIME const utc = split(date.time_since_epoch());
    SYSTEMTIME local{};
    SystemTimeToTzSpecificLocalTimeEx(
       nullptr,
       &utc,
       &local);
    return local_seconds(join(local));
}

sys_seconds from_local(local_seconds local) {
    SYSTEMTIME const parts = split(local.time_since_epoch());
    SYSTEMTIME utc{};
    TzSpecificLocalTimeToSystemTimeEx(
       nullptr,
       &parts,
       &utc);
    return sys_seconds(join(utc));
}

std::string date_label(local_seconds local,
                       DateParts parts) {
    std::string text = parts != DateParts::Time ? format_date(local, DATE_SHORTDATE) : "";
    if (parts != DateParts::Date) {
        SYSTEMTIME const clock = split(local.time_since_epoch());
        std::array<wchar_t, 64> time{};
        GetTimeFormatEx(
           LOCALE_NAME_USER_DEFAULT,
           TIME_NOSECONDS,
           &clock,
           nullptr,
           time.data(),
           static_cast<int>(time.size()));
        text += (text.empty() ? "" : "  ") + narrow(time.data());
    }
    return text;
}

std::string day_label(local_days day) {
    return format_date(day, DATE_LONGDATE);
}

std::string month_label(year_month month) {
    return format_date(local_days(month / 1), DATE_YEARMONTH);
}

std::string weekday_label(unsigned from_monday) {
    std::array<wchar_t, 32> text{};
    GetLocaleInfoEx(
       LOCALE_NAME_USER_DEFAULT,
       LOCALE_SSHORTESTDAYNAME1 + from_monday,
       text.data(),
       static_cast<int>(text.size()));
    return narrow(text.data());
}

unsigned first_weekday() {
    DWORD value = 0;
    GetLocaleInfoEx(
       LOCALE_NAME_USER_DEFAULT,
       LOCALE_IFIRSTDAYOFWEEK | LOCALE_RETURN_NUMBER,
       reinterpret_cast<wchar_t *>(&value),
       sizeof value / sizeof(wchar_t));
    return value;
}

} // namespace composi::ui
