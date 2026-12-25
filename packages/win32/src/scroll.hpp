#pragma once

#include "safe_area.hpp"
#include "visual.hpp"

#include "composi/layout/lazy_stack.hpp"
#include "composi/layout/node.hpp"
#include "composi/ui/widgets.hpp"

#include <optional>
#include <vector>

namespace composi::ui {

/// The element of Scroll: a container that cuts its content, a document inside it, and our own scroll bar.
/// The app knows the final offset at once, and the compositor moves the document there. A step of the wheel thus looks smooth
/// without an update, and a lazy stack can create its items before they are visible.
class ScrollElement : public layout::Element, public Visual, public SafeArea {
public:
    explicit ScrollElement(Axis axis);
    ~ScrollElement() override;

    Align start = Align::Start;

    wuc::ContainerVisual visual() const override {
        return visual_;
    }
    wuc::ContainerVisual content() const override {
        return document_;
    }
    Point content_offset() const override {
        return axis_ == Axis::Vertical ? Point{0, -offset_} : Point{-offset_, 0};
    }
    Visual const &scroll() const override {
        return *this;
    }
    bool accepts_insets() const override {
        return axis_ == Axis::Vertical;
    }

    Hits hits() const override {
        return Hits::All;
    }
    bool cuts_content() const override {
        return true;
    }
    bool takes_press() const override {
        return true;
    }
    bool covers_content(Point at) const override;
    bool press(Pointer const &pointer) override;
    void drag(Pointer const &pointer) override;
    void release(Pointer const &) override {
        grab_.reset();
    }
    void cancel_press() override {
        grab_.reset();
    }
    bool wheel(Point distance,
               bool smooth) override;
    bool lets_drag_out() const override {
        return !grab_;
    }

    double offset() const {
        return offset_;
    }
    void scroll_to(double offset,
                   bool smooth);

    /// Scrolls until a part of the content is visible.
    void reveal(Rect const &rect_in_window);

    /// Shows the scroll bar of the scrolls below the pointer, and hides the others.
    static void update_bars(WindowElement const &window,
                            std::optional<Point> pointer);

    /// Asks each LazyColumn and each LazyRow for the items near its visible part. Call it after each layout and each scroll.
    /// Returns true if a drain() and a layout must follow.
    static bool request_items();

protected:
    Size pick_size(Proposal proposal) override;
    void place_children(Proposal proposal,
                        Size size) override;
    void placed(Motion motion) override;

private:
    struct Lazy {
        layout::LazyStackElement *stack;
        double offset; // its place in the document, along the axis
    };
    struct Thumb {
        double start;
        double length;
        double per_point; // the distance of the thumb for one point of the content
    };

    bool is_at_end() const {
        return offset_ + along(viewport_) >= along(content_) + placed_insets_.bottom - 1;
    }
    double min_offset() const {
        return -placed_insets_.top;
    }
    double max_offset() const;
    void find_lazy(layout::Element &element,
                   double offset);

    /// Scrolls to the item that a lazy stack wants to show.
    void reveal_items();

    /// The offset that keeps the first visible item in its place, or nothing if that item is not in a lazy stack.
    std::optional<double> anchor() const;

    /// Moves the content without a change of what the user sees, because something before the visible part has a new length.
    void shift(double distance);
    std::optional<Thumb> thumb() const; // nothing if all the content is visible
    void place_bar();

    double along(Size size) const {
        return axis_ == Axis::Vertical ? size.height : size.width;
    }
    double along(Point point) const {
        return axis_ == Axis::Vertical ? point.y : point.x;
    }
    double across(Size size) const {
        return axis_ == Axis::Vertical ? size.width : size.height;
    }
    double across(Point point) const {
        return axis_ == Axis::Vertical ? point.x : point.y;
    }

    /// The offer to the content: the size across the axis, and the ideal size along it.
    Proposal space_for_content(Proposal proposal) const;

    Axis axis_;
    wuc::ContainerVisual visual_ = Graphics::get().compositor().CreateContainerVisual();
    wuc::ContainerVisual document_ = Graphics::get().compositor().CreateContainerVisual();
    wuc::ShapeVisual bar_ = Graphics::get().compositor().CreateShapeVisual();
    wuc::CompositionRoundedRectangleGeometry bar_shape_ = Graphics::get().compositor().CreateRoundedRectangleGeometry();

    /// The compositor adds both values, in pixels: `moving` can have a motion, and `base` changes at once.
    wuc::CompositionPropertySet position_ = Graphics::get().compositor().CreatePropertySet();
    Moving<float> moving_;
    float base_ = 0;
    Moving<float> bar_opacity_;

    double offset_ = 0;
    std::optional<double> grab_; // the place of the press in the thumb
    double last_scale_ = 0;
    Size viewport_;          // the size of the visible part
    Size content_;           // the size of the document
    Insets placed_insets_;   // of the last layout
    std::vector<Lazy> lazy_; // from the last layout
    bool follow_end_ = true; // the user sees the end, and it must stay visible
};

} // namespace composi::ui
