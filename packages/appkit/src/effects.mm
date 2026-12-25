#include "composi/ui/effects.hpp"

#include "composi/ui/platform/secondary_click.hpp"
#include "pass_view.hpp"
#include "text.hpp"
#include "visual.hpp"

#include "composi/layout/node.hpp"

#include <memory>
#include <utility>

namespace composi::ui {
namespace {

class EffectElement : public layout::WrapperElement, public Visual {
public:
    ~EffectElement() override {
        detach(view_);
    }
    NSView *view() const override {
        return view_;
    }
    CALayer *layer() const override {
        return view_.layer;
    }
    ComposiPassView *pass_view() const {
        return view_;
    }
    void placed() override {
        view_.alphaValue = opacity;
    }

    double opacity = 1; // the view gets it in placed(), so that an animation knows the old one

private:
    ComposiPassView *view_ = [[ComposiPassView alloc] initWithFrame:NSZeroRect];
};

NSCursor *native(CursorShape shape) {
    switch (shape) {
    case CursorShape::Arrow:
        return NSCursor.arrowCursor;
    case CursorShape::Hand:
        return NSCursor.pointingHandCursor;
    case CursorShape::Text:
        return NSCursor.IBeamCursor;
    case CursorShape::Crosshair:
        return NSCursor.crosshairCursor;
    case CursorShape::NotAllowed:
        return NSCursor.operationNotAllowedCursor;
    case CursorShape::Grab:
        return NSCursor.openHandCursor;
    case CursorShape::Grabbing:
        return NSCursor.closedHandCursor;
    case CursorShape::ResizeHorizontal:
        return NSCursor.resizeLeftRightCursor;
    case CursorShape::ResizeVertical:
        return NSCursor.resizeUpDownCursor;
    }
    return NSCursor.arrowCursor;
}

void configure(ComposiPassView *view,
               Shadow const &style) {
    NSShadow *shadow = [[NSShadow alloc] init];
    shadow.shadowColor = native_color({.color = style.color.current()});
    shadow.shadowBlurRadius = style.radius;
    shadow.shadowOffset = NSMakeSize(style.offset.x, style.offset.y); // down, because the view is flipped
    view.shadow = shadow;
}

void configure(ComposiPassView *view,
               Tooltip const &tooltip) {
    view.catches = YES;
    view.toolTip = tooltip.text.empty() ? nil : native_string(tooltip.text);
}

void configure(ComposiPassView *view,
               Cursor const &cursor) {
    view.catches = YES;
    view.pointer = native(cursor.shape);
}

void configure(ComposiPassView *view,
               SecondaryClick const &click) {
    view.catches = YES;
    view.secondaryClick = click.action;
}

template <class Modifier>
void configure(EffectElement &element,
               Modifier const &modifier) {
    configure(element.pass_view(), modifier);
}
void configure(EffectElement &element,
               Opacity const &opacity) {
    element.opacity = opacity.value;
}

template <class Modifier>
struct EffectNode : layout::WrapperNode {
    Modifier modifier;
    EffectNode(NodePtr node,
               Modifier m)
        : WrapperNode(std::move(node)),
          modifier(std::move(m)) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<EffectElement>();
    }
    void update(layout::Element &element) const override {
        configure(static_cast<EffectElement &>(element), modifier);
    }
};

template <class Modifier>
Chain effect(Chain chain,
             Modifier modifier) {
    return Chain{std::make_shared<EffectNode<Modifier>>(
       std::move(chain).release(),
       std::move(modifier))};
}

} // namespace

Chain operator|(Chain chain,
                Opacity opacity) {
    return effect(std::move(chain), opacity);
}
Chain operator|(Chain chain,
                Shadow shadow) {
    return effect(std::move(chain), shadow);
}
Chain operator|(Chain chain,
                Tooltip tooltip) {
    return effect(std::move(chain), std::move(tooltip));
}
Chain operator|(Chain chain,
                Cursor cursor) {
    return effect(std::move(chain), cursor);
}
Chain operator|(Chain chain,
                SecondaryClick click) {
    return effect(std::move(chain), std::move(click));
}

} // namespace composi::ui
