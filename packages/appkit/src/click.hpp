#pragma once

#include "visual.hpp"

#include "composi/layout/node.hpp"

#include <functional>
#include <string>

@class ComposiClickView;

namespace composi::ui {

/// The element of OnClick: a view around the layers of its content.
class ClickElement : public layout::WrapperElement, public Visual {
public:
    ClickElement();
    ~ClickElement() override;

    // For VoiceOver.
    std::string label; // replaces the texts inside
    std::string title; // if the element has no text
    std::string hint;

    /// Without `enabled`, the element ignores a click. It is pale then and during a press, but with `report` the content draws that.
    /// `report` gets true when a press starts, and false when it ends or leaves the element.
    void set(std::function<void()> action,
             bool enabled,
             std::function<void(bool)> report = {});

    /// The view calls it for each change of the press.
    void report_press(bool pressed) const;
    bool draws_press() const {
        return static_cast<bool>(report_);
    }

    bool activate() override;

    NSView *view() const override;
    NSView *focus_view() const override {
        return view();
    }
    CALayer *layer() const override;

private:
    std::function<void()> action_;
    std::function<void(bool)> report_;
    bool enabled_ = true;
    ComposiClickView *view_;
};

} // namespace composi::ui
