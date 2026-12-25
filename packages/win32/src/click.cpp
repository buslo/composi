#include "click.hpp"

#include <functional>
#include <utility>

namespace composi::ui {

void ClickElement::set(std::function<void()> action,
                       bool enabled,
                       std::function<void(bool)> report) {
    action_ = std::move(action);
    report_ = std::move(report);
    enabled_ = enabled;
    pressed_ = pressed_ && enabled;
    fade(); // no report, because this runs during an update
}

void ClickElement::fade() const {
    visual().Opacity(report_ ? 1.0F : !enabled_ ? 0.4F
                                   : pressed_   ? 0.6F
                                                : 1.0F);
}

void ClickElement::show_pressed(bool pressed) {
    if (pressed == pressed_) {
        return;
    }
    pressed_ = pressed;
    fade();
    if (report_) {
        report_(pressed);
    }
}

bool ClickElement::press(Pointer const &) {
    show_pressed(enabled_);
    return true;
}

void ClickElement::drag(Pointer const &pointer) {
    show_pressed(enabled_ && has_point(pointer.at));
}

void ClickElement::release(Pointer const &pointer) {
    bool const click = pressed_ && has_point(pointer.at);
    show_pressed(false);
    if (click) {
        activate();
    }
}

void ClickElement::cancel_press() {
    show_pressed(false);
}

bool ClickElement::key(KeyPress const &press) {
    return (press == KeyPress{.key = kSpaceKey} || press == KeyPress{.key = kReturnKey}) && activate();
}

bool ClickElement::activate() {
    if (!enabled_) {
        return false;
    }
    std::function<void()> const action = action_; // a copy, because the action can replace the original
    if (action) {
        action();
    }
    return true;
}

} // namespace composi::ui
