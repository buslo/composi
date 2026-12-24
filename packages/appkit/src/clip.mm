#include "clip.hpp"

#include "outline.hpp"

#include <algorithm>
#include <optional>

/// Cuts the clicks to the shape too. A click outside it, or on a part without a view, goes to the view behind.
@interface ComposeClipView : NSView
@property(nonatomic) CGPathRef path;
@end

@implementation ComposeClipView

- (void)dealloc {
    CGPathRelease(_path);
}

- (void)setPath:(CGPathRef)path {
    CGPathRetain(path);
    CGPathRelease(_path);
    _path = path;
}

- (BOOL)isFlipped {
    return YES;
}

- (NSView *)hitTest:(NSPoint)point {
    NSPoint const inside = [self convertPoint:point fromView:self.superview];
    if (!CGPathContainsPoint(_path, nullptr, inside, false)) {
        return nil;
    }
    NSView *hit = [super hitTest:point];
    return hit == self ? nil : hit;
}

@end

namespace compose::appkit {
namespace {

bool has_view(layout::Element const &element) {
    return std::ranges::any_of(element.children(), [](layout::Element const *child) {
        auto const *visual = dynamic_cast<Visual const *>(child);
        return visual != nullptr ? visual->view() != nil : has_view(*child);
    });
}

} // namespace

ClipElement::~ClipElement() {
    [layer_ removeFromSuperlayer];
    [view_ removeFromSuperview];
}

NSView *ClipElement::view() const {
    if (!has_view(*this)) {
        return nil;
    }
    if (view_ == nil) {
        view_ = [[ComposeClipView alloc] initWithFrame:NSZeroRect];
        view_.wantsLayer = YES;
    }
    return view_;
}

CALayer *ClipElement::layer() const {
    NSView *view = this->view();
    return view != nil ? view.layer : layer_;
}

void ClipElement::placed() {
    CALayer *layer = this->layer();
    if (layer != layer_) {
        [layer_ removeFromSuperlayer]; // the content got its first view
    }
    CGSize const size = layer.bounds.size;
    CGPathRef const path = create_path(shape, size);
    std::optional<double> const radius = corner_radius(shape, size);
    layer.cornerRadius = radius.value_or(0);
    layer.masksToBounds = radius.has_value();
    if (radius) {
        layer.mask = nil;
    } else {
        CAShapeLayer *mask = [CAShapeLayer layer];
        mask.frame = layer.bounds;
        mask.contentsScale = layer.contentsScale;
        mask.path = path;
        layer.mask = mask;
    }
    view_.path = path;
    view_.clipsToBounds = radius.has_value(); // AppKit writes masksToBounds from this
    CGPathRelease(path);
}

} // namespace compose::appkit
