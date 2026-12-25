#pragma once

#include "safe_area.hpp"
#include "visual.hpp"

#include "composi/layout/lazy_stack.hpp"
#include "composi/layout/node.hpp"
#include "composi/ui/widgets.hpp"

#include <optional>
#include <vector>

@class ComposiDocumentView;

namespace composi::ui {

/// The element of Scroll: an NSScrollView, and a document view with the content in it.
class ScrollElement : public layout::Element, public Visual, public SafeArea {
public:
    explicit ScrollElement(Axis axis);
    ~ScrollElement() override;

    Align start = Align::Start;

    NSView *view() const override {
        return view_;
    }
    NSView *content_view() const override;
    CALayer *layer() const override {
        return view_.layer;
    }
    NSView *scroll_view() const override {
        return view_;
    }
    bool accepts_insets() const override {
        return axis_ == Axis::Vertical;
    }
    void placed() override;

    /// Asks each LazyColumn and each LazyRow for the items near its visible part. Call it after each layout and each scroll.
    /// Returns true if a drain() and a layout must follow.
    static bool request_items();

protected:
    Size pick_size(Proposal proposal) override;
    void place_children(Proposal proposal,
                        Size size) override;

private:
    struct Lazy {
        layout::LazyStackElement *stack;
        double offset; // its place in the document, along the axis
    };

    bool is_at_end() const;
    void find_lazy(layout::Element &element,
                   double offset);

    /// Scrolls to the item that a lazy stack wants to show.
    void reveal_items();

    /// The offset that keeps the first visible item in its place, or nothing if that item is not in a lazy stack.
    std::optional<double> anchor() const;

    /// The part of a value along the axis.
    double along(NSPoint point) const {
        return axis_ == Axis::Vertical ? point.y : point.x;
    }
    double along(Size size) const {
        return axis_ == Axis::Vertical ? size.height : size.width;
    }

    /// The offer to the content: the size across the axis, and the ideal size along it.
    Proposal space_for_content(Proposal proposal) const;

    Axis axis_;
    NSScrollView *view_;
    ComposiDocumentView *document_;
    Size viewport_;          // the size of the visible part
    Size content_;           // the size of the document view
    Insets placed_insets_;   // the insets of the native view
    std::vector<Lazy> lazy_; // from the last layout
    bool follow_end_ = true; // the user sees the end, and it must stay visible
};

} // namespace composi::ui
