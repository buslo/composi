#include "fill.hpp"

#include "backdrop.hpp"
#include "moving_shape.hpp"
#include "outline.hpp"
#include "presentation.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>
#include <variant>

namespace composi::ui {
namespace {

bool is_in_popup(Visual const &visual) {
    Visual const *outer = &visual;
    while (outer->parent() != nullptr) {
        outer = outer->parent();
    }
    auto const *overlay = dynamic_cast<OverlayElement const *>(outer);
    return overlay != nullptr && overlay->has_popup();
}

} // namespace

struct FillElement::Plain {
    wuc::SpriteVisual sprite = Graphics::get().compositor().CreateSpriteVisual();
    ColorBrush brush;
    Plain() {
        sprite.Brush(brush.brush);
    }
};

struct FillElement::Drawn {
    wuc::ShapeVisual visual = Graphics::get().compositor().CreateShapeVisual();
    wuc::CompositionSpriteShape fill = Graphics::get().compositor().CreateSpriteShape();
    wuc::CompositionSpriteShape stroke = Graphics::get().compositor().CreateSpriteShape(); // in front of the fill
    ColorBrush fill_brush;
    ColorBrush stroke_brush;
    RoundRect fill_rect;
    RoundRect stroke_rect; // smaller, because a border is on the inside

    Drawn() {
        fill.FillBrush(fill_brush.brush);
        visual.Shapes().Append(fill);
    }

    void draw(Shape const &shape,
              Size size,
              double scale,
              Color const &color,
              std::optional<Line> const &line,
              double bleed,
              Motion motion) {
        auto const pixels = [&](double points) {
            return static_cast<float>(points * scale);
        };
        fill_brush.set(color, motion);
        bool const has_stroke = visual.Shapes().Size() > 1;
        if (line.has_value() != has_stroke) {
            if (line) {
                stroke.StrokeBrush(stroke_brush.brush);
                visual.Shapes().Append(stroke);
            } else {
                visual.Shapes().RemoveAtEnd();
            }
        }
        double const width = line ? line->width : 0;
        if (line) {
            stroke_brush.set(line->color, motion);
            stroke.StrokeThickness(pixels(width));
        }
        auto const radius = corner_radius(shape, size);
        if (!radius) {
            auto const path = make_composition_geometry(
               shape,
               size,
               scale);
            for (auto const &part : {fill, stroke}) {
                part.Geometry(path);
                part.Offset({pixels(bleed), pixels(bleed)});
            }
            return;
        }
        for (auto const &part : {fill, stroke}) {
            part.Offset({0, 0});
        }
        Rect const frame = shape_frame(shape, size);
        fill.Geometry(fill_rect.geometry);
        fill_rect.set(
           {pixels(frame.origin.x), pixels(frame.origin.y)},
           {pixels(frame.size.width), pixels(frame.size.height)},
           pixels(*radius),
           motion);
        if (line) {
            stroke.Geometry(stroke_rect.geometry);
            stroke_rect.set(
               {
                   pixels(frame.origin.x + width / 2),
                   pixels(frame.origin.y + width / 2),
               },
               {
                   pixels(std::max(0.0, frame.size.width - width)),
                   pixels(std::max(0.0, frame.size.height - width)),
               },
               pixels(std::max(0.0, *radius - width / 2)),
               motion);
        }
    }
};

struct FillElement::Blurred {
    wuc::ContainerVisual container = Graphics::get().compositor().CreateContainerVisual();
    wuc::ContainerVisual cut = Graphics::get().compositor().CreateContainerVisual(); // to the shape
    wuc::SpriteVisual backdrop = Graphics::get().compositor().CreateSpriteVisual();
    wuc::SpriteVisual tint = Graphics::get().compositor().CreateSpriteVisual();
    std::optional<Drawn> line;
    std::optional<Blend> blend; // of the backdrop that exists

    Blurred() {
        for (auto const &part : {backdrop, tint}) {
            part.RelativeSizeAdjustment({1, 1});
        }
        cut.RelativeSizeAdjustment({1, 1});
        cut.Children().InsertAtTop(backdrop);
        cut.Children().InsertAtTop(tint);
        container.Children().InsertAtTop(cut);
    }

    void draw(Shape const &shape,
              Size size,
              double scale,
              Material const &material,
              std::optional<Line> const &border,
              bool in_popup) {
        if (blend != material.blend) {
            blend = material.blend;
            backdrop.Brush(make_backdrop(material.blend, in_popup));
        }
        tint.Brush(Graphics::get().compositor().CreateColorBrush(native(backdrop_tint(
           material,
           backdrop.Brush() != nullptr))));
        bool const is_plain = std::holds_alternative<Rectangle>(shape);
        cut.Clip(is_plain ? nullptr : Graphics::get().compositor().CreateGeometricClip(make_composition_geometry(shape, size, scale)));
        if (border && !line) {
            line.emplace();
            container.Children().InsertAtTop(line->visual);
            line->visual.RelativeSizeAdjustment({1, 1});
        } else if (!border && line) {
            container.Children().Remove(line->visual);
            line.reset();
        }
        if (line) {
            line->draw(
               shape,
               size,
               scale,
               Color{0, 0, 0, 0},
               border,
               0,
               nullptr);
        }
    }
};

FillElement::FillElement()
    : plain_(std::make_unique<Plain>()) {}
FillElement::~FillElement() = default;

wuc::ContainerVisual FillElement::visual() const {
    if (plain_) {
        return plain_->sprite;
    }
    return drawn_ ? wuc::ContainerVisual(drawn_->visual) : blurred_->container;
}

double FillElement::bleed() const {
    return drawn_ && line_ && std::holds_alternative<Path>(shape_) ? line_->width : 0;
}

void FillElement::set(Shape const &shape,
                      Paint const &paint,
                      std::optional<Line> const &line) {
    shape_ = shape;
    paint_ = paint;
    line_ = line;
    changed_ = true;
    if (std::holds_alternative<Material>(paint)) {
        plain_.reset();
        drawn_.reset();
        blurred_ = blurred_ ? std::move(blurred_) : std::make_unique<Blurred>();
    } else if (!std::holds_alternative<Rectangle>(shape) || line) {
        plain_.reset();
        blurred_.reset();
        drawn_ = drawn_ ? std::move(drawn_) : std::make_unique<Drawn>();
    } else if (!drawn_ || blurred_) { // a shape can stay one, so that it can move to a rectangle
        blurred_.reset();
        plain_ = plain_ ? std::move(plain_) : std::make_unique<Plain>();
    }
}

void FillElement::redraw() {
    if (blurred_ && window() != nullptr) {
        blurred_->blend.reset();
        changed_ = true;
        placed(nullptr);
    }
}

void FillElement::placed(Motion motion) {
    Size const size = rect().size;
    if (!std::exchange(changed_, false) && size == size_ && drawn_scale_ == scale()) {
        return;
    }
    size_ = size;
    drawn_scale_ = scale();
    if (blurred_) {
        blurred_->draw(
           shape_,
           size,
           scale(),
           std::get<Material>(paint_),
           line_,
           is_in_popup(*this));
        return;
    }
    auto const &color = std::get<Color>(paint_);
    if (plain_) {
        plain_->brush.set(color, motion);
    } else {
        drawn_->draw(
           shape_,
           size,
           scale(),
           color,
           line_,
           bleed(),
           motion);
    }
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
