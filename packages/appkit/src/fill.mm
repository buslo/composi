#include "fill.hpp"

#include "outline.hpp"
#include "popup.hpp"

#include <algorithm>
#include <optional>
#include <utility>
#include <variant>

/// A click goes to the view behind, as for a layer.
@interface ComposiMaterialView : NSVisualEffectView
@end

@implementation ComposiMaterialView

- (BOOL)isFlipped {
    return YES;
}

- (NSView *)hitTest:(NSPoint)__unused point {
    return nil;
}

@end

namespace composi::ui {
namespace {

id native(Color const &color) {
    return CFBridgingRelease(CGColorCreateSRGB(
       color.red,
       color.green,
       color.blue,
       color.alpha));
}

NSVisualEffectMaterial native(MaterialKind kind) {
    switch (kind) {
    case MaterialKind::Window:
        return NSVisualEffectMaterialWindowBackground;
    case MaterialKind::Sidebar:
        return NSVisualEffectMaterialSidebar;
    case MaterialKind::TitleBar:
        return NSVisualEffectMaterialTitlebar;
    case MaterialKind::Header:
        return NSVisualEffectMaterialHeaderView;
    case MaterialKind::Menu:
        return NSVisualEffectMaterialMenu;
    case MaterialKind::Popover:
        return NSVisualEffectMaterialPopover;
    case MaterialKind::Sheet:
        return NSVisualEffectMaterialSheet;
    case MaterialKind::Hud:
        return NSVisualEffectMaterialHUDWindow;
    }
    return NSVisualEffectMaterialWindowBackground;
}

NSAppearance *native(std::optional<Appearance> appearance) {
    if (!appearance) {
        return nil; // the one of the window
    }
    return [NSAppearance appearanceNamed:*appearance == Appearance::Dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];
}

/// AppKit cuts a material only to an image. A rectangle needs none.
NSImage *mask(Shape const &shape,
              CGSize size) {
    if (std::holds_alternative<Rectangle>(shape) || size.width <= 0 || size.height <= 0) {
        return nil;
    }
    id const path = CFBridgingRelease(create_path(shape, size));
    return [NSImage imageWithSize:size
                          flipped:YES
                   drawingHandler:^BOOL(NSRect) {
                       CGContextRef context = NSGraphicsContext.currentContext.CGContext;
                       CGContextAddPath(context, (__bridge CGPathRef) path);
                       CGContextFillPath(context);
                       return YES;
                   }];
}

} // namespace

FillElement::~FillElement() {
    detach(layer_);
    detach(view_);
}

NSView *FillElement::view() const {
    return view_;
}
CALayer *FillElement::layer() const {
    return view_ != nil ? view_.layer : layer_;
}

void FillElement::set(Shape const &shape,
                      Paint const &paint,
                      std::optional<Line> const &line) {
    shape_ = shape;
    paint_ = paint;
    line_ = line;
    changed_ = true;
    auto const *material = std::get_if<Material>(&paint);
    if (material == nullptr) {
        [view_ removeFromSuperview];
        view_ = nil; // the next layout moves the layer to the parent
        return;
    }
    if (view_ == nil) {
        view_ = [[ComposiMaterialView alloc] initWithFrame:NSZeroRect];
        view_.wantsLayer = YES;
    }
    view_.material = native(material->kind);
    view_.appearance = native(material->appearance);
}

void FillElement::placed() {
    if (view_ != nil) {
        // In a popup, no element is behind the panel, so it shows a blur of the screen. The first level of a menu stays active behind the second one.
        bool const in_popup = is_popup(view_.window);
        bool const behind = in_popup || std::get<Material>(paint_).blend == Blend::BehindWindow;
        view_.blendingMode = behind ? NSVisualEffectBlendingModeBehindWindow : NSVisualEffectBlendingModeWithinWindow;
        view_.state = in_popup ? NSVisualEffectStateActive : NSVisualEffectStateFollowsWindowActiveState;
        if (layer_.superlayer != view_.layer) {
            [view_.layer addSublayer:layer_];
        }
        layer_.contentsScale = view_.window.backingScaleFactor;
        layer_.frame = view_.bounds;
        layer_.zPosition = 1; // in front of the layers that AppKit adds for the effect
    }
    CGSize const size = layer_.bounds.size;
    if (!std::exchange(changed_, false) && CGSizeEqualToSize(size, size_)) {
        return;
    }
    size_ = size;
    view_.maskImage = view_ != nil ? mask(shape_, size) : nil;
    auto const *color = std::get_if<Color>(&paint_);
    id const fill = native(color != nullptr ? *color : Color{.alpha = 0});
    id const line = native(line_ ? line_->color : Color{.alpha = 0});
    double const width = line_ ? line_->width : 0;
    std::optional<double> const radius = corner_radius(shape_, size);

    layer_.cornerRadius = radius.value_or(0);
    layer_.backgroundColor = radius ? (__bridge CGColorRef) fill : nullptr;
    layer_.borderColor = (__bridge CGColorRef) line;
    layer_.borderWidth = radius ? width : 0;

    CGPathRef const path = radius ? nullptr : create_path(shape_, size);
    layer_.path = path;
    CGPathRelease(path);
    layer_.fillColor = (__bridge CGColorRef) fill;
    layer_.strokeColor = (__bridge CGColorRef) line;
    layer_.lineWidth = width;
}

Size FillElement::pick_size(Proposal proposal) {
    if (std::holds_alternative<Circle>(shape_) && (proposal.width || proposal.height)) {
        double const side = std::min(
           proposal.width.value_or(kInfinity),
           proposal.height.value_or(kInfinity));
        return {side, side};
    }
    return {proposal.width.value_or(10), proposal.height.value_or(10)};
}

} // namespace composi::ui
