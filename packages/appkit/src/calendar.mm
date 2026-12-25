#include "composi/ui/platform/calendar.hpp"

#import <Foundation/Foundation.h>

#include <chrono>
#include <cmath>
#include <string>

namespace composi::ui {
namespace {

using namespace std::chrono;

/// Our calendar has the months of the Gregorian one, so the texts must have them too.
NSCalendar *gregorian(NSTimeZone *zone) {
    NSCalendar *calendar = [NSCalendar calendarWithIdentifier:NSCalendarIdentifierGregorian];
    calendar.locale = NSLocale.autoupdatingCurrentLocale;
    calendar.timeZone = zone;
    return calendar;
}

/// A formatter reads a local time as if it were UTC, so no time zone changes it again.
NSDateFormatter *make_formatter() {
    NSDateFormatter *formatter = [[NSDateFormatter alloc] init];
    NSTimeZone *utc = [NSTimeZone timeZoneForSecondsFromGMT:0];
    formatter.locale = NSLocale.autoupdatingCurrentLocale;
    formatter.calendar = gregorian(utc);
    formatter.timeZone = utc;
    return formatter;
}

std::string format(NSDateFormatter *formatter,
                   local_seconds local) {
    NSDate *date = [NSDate dateWithTimeIntervalSince1970:static_cast<NSTimeInterval>(local.time_since_epoch().count())];
    return [formatter stringFromDate:date].UTF8String;
}

} // namespace

local_seconds to_local(sys_seconds date) {
    NSDate *native = [NSDate dateWithTimeIntervalSince1970:static_cast<NSTimeInterval>(date.time_since_epoch().count())];
    return local_seconds(date.time_since_epoch() + seconds([NSTimeZone.localTimeZone secondsFromGMTForDate:native]));
}

sys_seconds from_local(local_seconds local) {
    auto const day = floor<days>(local);
    year_month_day const date(day);
    hh_mm_ss const time(local - day);
    NSDateComponents *parts = [[NSDateComponents alloc] init];
    parts.year = static_cast<int>(date.year());
    parts.month = static_cast<unsigned>(date.month());
    parts.day = static_cast<unsigned>(date.day());
    parts.hour = time.hours().count();
    parts.minute = time.minutes().count();
    parts.second = time.seconds().count();
    NSDate *native = [gregorian(NSTimeZone.localTimeZone) dateFromComponents:parts];
    return sys_seconds(seconds(std::llround(native.timeIntervalSince1970)));
}

std::string date_label(local_seconds local,
                       DateParts parts) {
    static NSDateFormatter *const formatter = make_formatter();
    formatter.dateStyle = parts != DateParts::Time ? NSDateFormatterShortStyle : NSDateFormatterNoStyle;
    formatter.timeStyle = parts != DateParts::Date ? NSDateFormatterShortStyle : NSDateFormatterNoStyle;
    return format(formatter, local);
}

std::string day_label(local_days day) {
    static NSDateFormatter *const formatter = [] {
        NSDateFormatter *made = make_formatter();
        made.dateStyle = NSDateFormatterFullStyle;
        return made;
    }();
    return format(formatter, day);
}

std::string month_label(year_month month) {
    static NSDateFormatter *const formatter = [] {
        NSDateFormatter *made = make_formatter();
        [made setLocalizedDateFormatFromTemplate:@"yMMMM"];
        return made;
    }();
    return format(formatter, local_days(month / 1));
}

std::string weekday_label(unsigned from_monday) {
    static NSDateFormatter *const formatter = make_formatter();
    return formatter.veryShortStandaloneWeekdaySymbols[(from_monday + 1) % 7].UTF8String; // these start with Sunday
}

unsigned first_weekday() {
    return static_cast<unsigned>((NSCalendar.currentCalendar.firstWeekday + 5) % 7); // 1 is Sunday there
}

} // namespace composi::ui
