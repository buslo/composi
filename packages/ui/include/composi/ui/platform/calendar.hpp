#pragma once

#include "composi/ui/controls.hpp"

#include <chrono>
#include <string>

/// What a DatePicker needs from the system: its time zone, and its names and formats. The calendar itself is our own.
namespace composi::ui {

/// A date in the time zone of the system, and back.
std::chrono::local_seconds to_local(std::chrono::sys_seconds date);
std::chrono::sys_seconds from_local(std::chrono::local_seconds local);

/// The short date and the time without seconds, for the button.
std::string date_label(std::chrono::local_seconds local,
                       DateParts parts);

/// The full name of a day, for a screen reader.
std::string day_label(std::chrono::local_days day);

/// "May 2024"
std::string month_label(std::chrono::year_month month);

/// The shortest name of a day of the week. 0 is Monday.
std::string weekday_label(unsigned from_monday);

/// 0 for a week that starts on Monday, and 6 for Sunday.
unsigned first_weekday();

} // namespace composi::ui
