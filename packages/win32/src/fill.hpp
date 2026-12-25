#pragma once

#include "visual.hpp"

#include "composi/layout/element.hpp"
#include "composi/ui/widgets.hpp"

#include <memory>
#include <optional>

namespace composi::ui {

/// A Border with the color of the current theme.
struct Line {
    Color color;
    double width = 1;
    bool operator==(Line const &) const = default;
};

/// The element of Fill(). A plain rectangle is a sprite, because that is the fastest visual. The others are vector shapes, so that
/// the compositor can move their size, their corners, and their colors. A material is a container with its backdrop.
class FillElement : public layout::Element, public Visual {
public:
    FillElement();
    ~FillElement() override;

    void set(Shape const &shape,
             Paint const &paint,
             std::optional<Line> const &line);
    Paint const &paint() const {
        return paint_;
    }
    wuc::ContainerVisual visual() const override;
    void redraw() override;

protected:
    Size pick_size(Proposal proposal) override;
    bool can_resize() const override {
        return true;
    }
    double bleed() const override;
    void placed(Motion motion) override;

private:
    struct Plain;
    struct Drawn;
    struct Blurred;

    Shape shape_;
    Paint paint_;
    std::optional<Line> line_;
    bool changed_ = true;
    Size size_;
    double drawn_scale_ = 0;

    // Exactly one of them exists.
    std::unique_ptr<Plain> plain_;
    std::unique_ptr<Drawn> drawn_;
    std::unique_ptr<Blurred> blurred_;
};

} // namespace composi::ui
