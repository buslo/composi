#pragma once

#include "safe_area.hpp"
#include "visual.hpp"

#include "compose/appkit/widgets.hpp"
#include "compose/layout/node.hpp"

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

protected:
    Size pick_size(Proposal proposal) override;
    void place_children(Proposal proposal, Size size) override;

private:
    bool is_at_end() const;

    NSScrollView *view_;
    NSView *document_;
    Size viewport_;          // the size of the visible part
    Size content_;           // the size of the document view
    Insets placed_insets_;   // the insets of the native view
    bool follow_end_ = true; // the user sees the end, and it must stay visible
};

} // namespace compose::appkit
