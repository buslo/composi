#pragma once

#include "safe_area.hpp"
#include "visual.hpp"

#include "compose/appkit/widgets.hpp"
#include "compose/layout/lazy_column.hpp"
#include "compose/layout/node.hpp"

#include <optional>
#include <vector>

namespace compose::appkit {

/// The element of Scroll: an NSScrollView, and a document view with the content in it.
class ScrollElement : public layout::Element, public Visual, public SafeArea {
public:
    ScrollElement();
    ~ScrollElement() override;

    Align start = Align::Start;

    NSView *view() const override { return view_; }
    NSView *content_view() const override { return document_; }
    CALayer *layer() const override { return view_.layer; }
    NSView *scroll_view() const override { return view_; }
    void placed() override;

    /// Asks each LazyColumn for the rows near its visible part. Call it after each layout and each scroll.
    /// Returns true if a drain() and a layout must follow.
    static bool request_rows();

protected:
    Size pick_size(Proposal proposal) override;
    void place_children(Proposal proposal, Size size) override;

private:
    struct Lazy {
        layout::LazyColumnElement *column;
        double y; // its place in the document
    };

    bool is_at_end() const;
    void find_lazy(layout::Element &element, double y);

    /// The offset that keeps the first visible row in its place, or nothing if that row is not in a LazyColumn.
    std::optional<double> anchor() const;

    NSScrollView *view_;
    NSView *document_;
    Size viewport_;          // the size of the visible part
    Size content_;           // the size of the document view
    Insets placed_insets_;   // the insets of the native view
    std::vector<Lazy> lazy_; // from the last layout
    bool follow_end_ = true; // the user sees the end, and it must stay visible
};

} // namespace compose::appkit
