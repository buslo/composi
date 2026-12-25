#include "composi/ui/effects.hpp"

#include "composi/ui/platform/secondary_click.hpp"
#include "visual.hpp"

#include "composi/layout/node.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace composi::ui {
namespace {

class OpacityElement : public layout::WrapperElement, public ContainerPart {
public:
    void set(Opacity const &opacity) {
        value_ = static_cast<float>(opacity.value);
    }

protected:
    void placed(Motion motion) override {
        moving_.write(
           visual(),
           L"Opacity",
           value_,
           motion,
           [&](float value) {
               visual().Opacity(value);
           });
    }

private:
    float value_ = 1;
    Moving<float> moving_;
};

/// The shadow is behind the content and takes its shape from a picture of it. A LayerVisual would do the same with less code,
/// but a material inside it could not see the elements behind the layer.
class ShadowElement : public layout::WrapperElement, public MovingPart {
public:
    ShadowElement() {
        wuc::Compositor const &compositor = Graphics::get().compositor();
        picture_ = compositor.CreateVisualSurface();
        picture_.SourceVisual(content());
        shadow_ = compositor.CreateDropShadow();
        shadow_.Mask(compositor.CreateSurfaceBrush(picture_));
        sprite_ = compositor.CreateSpriteVisual();
        sprite_.Shadow(shadow_);
        visual().Children().InsertAtBottom(sprite_);
    }
    void set(Shadow const &shadow) {
        style_ = shadow;
        color_ = shadow.color.current();
    }

protected:
    void placed(Motion) override {
        float2 const size{pixels(rect().size.width), pixels(rect().size.height)};
        content().Size(size);
        picture_.SourceSize(size);
        sprite_.Size(size);
        shadow_.BlurRadius(pixels(style_.radius));
        shadow_.Offset({
            pixels(style_.offset.x),
            pixels(style_.offset.y),
            0,
        });
        Color opaque = color_;
        opaque.alpha = 1;
        shadow_.Color(native(opaque));
        shadow_.Opacity(static_cast<float>(color_.alpha));
    }

private:
    Shadow style_;
    Color color_;
    wuc::CompositionVisualSurface picture_{nullptr};
    wuc::DropShadow shadow_{nullptr};
    wuc::SpriteVisual sprite_{nullptr};
};

class TooltipElement : public layout::WrapperElement, public ContainerPart {
public:
    void set(Tooltip const &tooltip) {
        text_ = tooltip.text;
    }
    Hits hits() const override {
        return Hits::All;
    }
    std::string tooltip() const override {
        return text_;
    }

private:
    std::string text_;
};

class CursorElement : public layout::WrapperElement, public ContainerPart {
public:
    void set(Cursor const &cursor) {
        shape_ = cursor.shape;
    }
    Hits hits() const override {
        return Hits::All;
    }
    std::optional<CursorShape> cursor(Point) const override {
        return shape_;
    }

private:
    CursorShape shape_ = CursorShape::Arrow;
};

class SecondaryClickElement : public layout::WrapperElement, public ContainerPart {
public:
    void set(SecondaryClick const &click) {
        action_ = click.action;
    }
    Hits hits() const override {
        return Hits::All;
    }
    bool secondary_press(Pointer const &pointer) override {
        auto const action = action_; // a copy, because the action can replace the original
        if (action) {
            action(pointer.at);
        }
        return static_cast<bool>(action);
    }

private:
    std::function<void(Point)> action_;
};

template <class EffectElement, class Modifier>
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
        static_cast<EffectElement &>(element).set(modifier);
    }
};

template <class EffectElement, class Modifier>
Chain effect(Chain chain,
             Modifier modifier) {
    return Chain{std::make_shared<EffectNode<EffectElement, Modifier>>(
       std::move(chain).release(),
       std::move(modifier))};
}

} // namespace

Chain operator|(Chain chain,
                Opacity opacity) {
    return effect<OpacityElement>(std::move(chain), opacity);
}
Chain operator|(Chain chain,
                Shadow shadow) {
    return effect<ShadowElement>(std::move(chain), shadow);
}
Chain operator|(Chain chain,
                Tooltip tooltip) {
    return effect<TooltipElement>(std::move(chain), std::move(tooltip));
}
Chain operator|(Chain chain,
                Cursor cursor) {
    return effect<CursorElement>(std::move(chain), cursor);
}
Chain operator|(Chain chain,
                SecondaryClick click) {
    return effect<SecondaryClickElement>(std::move(chain), std::move(click));
}

} // namespace composi::ui
