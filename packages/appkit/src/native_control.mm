#include "native_control.hpp"

#include "text.hpp"

#include <chrono>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <utility>

@interface ComposeTarget : NSObject
@property(nonatomic) std::function<void()> changed;
@end

@implementation ComposeTarget

- (void)changed:(id)__unused sender {
    _changed();
}

@end

namespace compose::appkit {

/// The frame of a native control can be larger than the part that the user sees.
void NativeControlElement::placed() { view().frame = [view() frameForAlignmentRect:view().frame]; }

void NativeControlElement::set_label(std::string const &label) const { view().accessibilityLabel = label.empty() ? nil : native_string(label); }

layout::Size NativeControlElement::pick_size(layout::Proposal proposal) {
    NSSize const size = view().intrinsicContentSize;
    return {size.width == NSViewNoIntrinsicMetric ? proposal.width.value_or(160) : size.width, size.height};
}

void NativeControlElement::set_enabled(bool enabled) const { static_cast<NSControl *>(view()).enabled = enabled; }

NSView *NativeControlElement::focus_view() const { return [view() isKindOfClass:NSControl.class] && static_cast<NSControl *>(view()).enabled ? view() : nil; }

void NativeControlElement::connect(NSControl *control, std::function<void()> changed) {
    target_ = [[ComposeTarget alloc] init];
    target_.changed = std::move(changed);
    control.wantsLayer = YES;
    control.target = target_;
    control.action = @selector(changed:);
}

namespace {

NSDate *native(std::chrono::sys_seconds date) { return [NSDate dateWithTimeIntervalSince1970:static_cast<NSTimeInterval>(date.time_since_epoch().count())]; }

} // namespace

DatePickerElement::DatePickerElement() {
    connect(view_, [this] { *state_ = Date(std::chrono::seconds(std::llround(std::floor(view_.dateValue.timeIntervalSince1970)))); });
    view_.datePickerStyle = NSDatePickerStyleTextFieldAndStepper;
}

DatePickerElement::~DatePickerElement() { [view_ removeFromSuperview]; }

void DatePickerElement::set(State<Date> const &state, Date value, DatePickerOptions const &options) {
    state_.emplace(state);
    NSDatePickerElementFlags const date = options.parts != DateParts::Time ? NSDatePickerElementFlagYearMonthDay : 0;
    NSDatePickerElementFlags const time = options.parts != DateParts::Date ? NSDatePickerElementFlagHourMinute : 0;
    if (view_.datePickerElements != (date | time)) {
        view_.datePickerElements = date | time;
    }
    view_.minDate = options.min ? native(*options.min) : nil;
    view_.maxDate = options.max ? native(*options.max) : nil;
    if (![view_.dateValue isEqualToDate:native(value)]) { // the user can be in the middle of the input
        view_.dateValue = native(value);
    }
}

ProgressElement::ProgressElement(NSProgressIndicatorStyle style) {
    view_.wantsLayer = YES;
    view_.style = style;
    view_.minValue = 0;
    view_.maxValue = 1;
}

ProgressElement::~ProgressElement() {
    [view_ stopAnimation:nil];
    [view_ removeFromSuperview];
}

void ProgressElement::set(std::optional<double> fraction, NSControlSize size) {
    view_.controlSize = size;
    view_.indeterminate = !fraction.has_value();
    if (fraction) {
        [view_ stopAnimation:nil];
        view_.doubleValue = *fraction;
    } else {
        [view_ startAnimation:nil];
    }
}

} // namespace compose::appkit
