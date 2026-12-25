#pragma once

#include "visual.hpp"

#include "composi/layout/node.hpp"

#include <functional>
#include <optional>

@class ComposiHoverView;

/// Follows the pointer for all elements in its window, because AppKit sends no event to a view that appears, moves, or
/// scrolls below a pointer that does not move.
@interface ComposiPointerView : NSView
@property(nonatomic) std::optional<NSPoint> pointer; // the place in the window, or nothing outside of it
- (void)followPointer:(NSTrackingAreaOptions)when;
- (void)reportHover;
@end

namespace composi::ui {

/// The element of Hovered: a view around its content that knows if the pointer is on it.
class HoverElement : public layout::WrapperElement, public Visual {
public:
    HoverElement();
    ~HoverElement() override;

    /// `hovered` is the committed value of the State. `report` writes a new value to it.
    void set(bool hovered,
             std::function<void(bool)> report);

    NSView *view() const override;
    CALayer *layer() const override;

    /// Writes each change in `window` to its State. `pointer` is the place in the window, or nothing if the pointer is outside.
    static void report_all(NSWindow *window,
                           std::optional<NSPoint> pointer);

private:
    std::function<void(bool)> report_;
    bool state_ = false; // the value of the State, as far as this element knows
    ComposiHoverView *view_;
};

} // namespace composi::ui
