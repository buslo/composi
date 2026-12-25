#pragma once

#include "visual.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/shape.hpp"

@class ComposiClipView;

namespace composi::ui {

/// The element of Clip: a layer around the layers of its content.
/// It is a view only if its content has a view, because AppKit cannot put a view into a plain layer.
/// The native view of a removed element counts too, until its way out ends.
class ClipElement : public layout::WrapperElement, public Visual {
public:
    ~ClipElement() override;

    Shape shape;

    NSView *view() const override;
    CALayer *layer() const override;
    bool can_resize() const override {
        return true;
    }
    void placed() override;

private:
    CALayer *layer_ = [CALayer layer];
    mutable ComposiClipView *view_ = nil; // view() makes it at the first use
};

} // namespace composi::ui
