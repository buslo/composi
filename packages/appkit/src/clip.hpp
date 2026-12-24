#pragma once

#include "visual.hpp"

#include "compose/appkit/shape.hpp"
#include "compose/layout/node.hpp"

@class ComposeClipView;

namespace compose::appkit {

/// The element of Clip: a layer around the layers of its content.
/// It is a view only if its content has a view, because AppKit cannot put a view into a plain layer.
class ClipElement : public layout::WrapperElement, public Visual {
public:
    ~ClipElement() override;

    Shape shape;

    NSView *view() const override;
    CALayer *layer() const override;
    bool can_resize() const override { return true; }
    void placed() override;

private:
    CALayer *layer_ = [CALayer layer];
    mutable ComposeClipView *view_ = nil; // view() makes it at the first use
};

} // namespace compose::appkit
