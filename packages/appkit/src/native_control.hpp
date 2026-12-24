#pragma once

#include "visual.hpp"

#include "compose/appkit/controls.hpp"
#include "compose/layout/element.hpp"

#include <chrono>
#include <functional>
#include <optional>
#include <string>

@class ComposeTarget;

namespace compose::appkit {

/// The part that the native controls share. A subclass owns the view.
class NativeControlElement : public layout::Element, public Visual {
public:
    CALayer *layer() const override { return view().layer; }
    NSView *focus_view() const override;
    void placed() override;

    /// An empty label removes the label.
    void set_label(std::string const &label) const;
    void set_enabled(bool enabled) const;

protected:
    /// The size of the control. A control without its own width takes the offered one.
    layout::Size pick_size(layout::Proposal proposal) override;

    /// Calls `changed` when the user changes the value.
    void connect(NSControl *control, std::function<void()> changed);

private:
    ComposeTarget *target_; // the control keeps no reference, so nothing calls `changed` after this element
};

/// The element of DatePicker().
class DatePickerElement : public NativeControlElement {
public:
    using Date = std::chrono::sys_seconds;
    DatePickerElement();
    ~DatePickerElement() override;

    /// `value` is the committed value of `state`.
    void set(State<Date> const &state, Date value, DatePickerOptions const &options);
    NSView *view() const override { return view_; }

private:
    std::optional<State<Date>> state_;
    NSDatePicker *view_ = [[NSDatePicker alloc] initWithFrame:NSZeroRect];
};

/// The element of ProgressView() and of Spinner().
class ProgressElement : public NativeControlElement {
public:
    explicit ProgressElement(NSProgressIndicatorStyle style);
    ~ProgressElement() override;

    /// Without a fraction, the indicator moves all the time.
    void set(std::optional<double> fraction, NSControlSize size);

    NSView *view() const override { return view_; }

private:
    NSProgressIndicator *view_ = [[NSProgressIndicator alloc] initWithFrame:NSZeroRect];
};

} // namespace compose::appkit
