#pragma once

#include "transition.hpp"
#include "visual.hpp"

#include "composi/layout/element.hpp"

#include <optional>
#include <vector>

namespace composi::ui {

/// Copies the frames of the layout to the visuals, and puts each visual into the one around it.
class Placer {
public:
    explicit Placer(WindowElement &window);

    /// Places everything inside `element`. `parent` is its Visual, or null for the window.
    /// `front` goes in front of the children.
    void place_all(layout::Element const &element,
                   Point origin,
                   Visual *parent,
                   std::vector<wuc::Visual> front = {},
                   Motion motion = nullptr);

    /// The place on whole pixels, so that a text and a thin line stay sharp.
    Rect on_pixels(Point origin,
                   Size size) const;

    /// Starts the way in of each new element.
    void animate_in() const;

private:
    void place(layout::Element const &element,
               Point origin,
               Visual *parent,
               std::vector<wuc::Visual> &shown,
               Motion motion);

    WindowElement &window_;
    double scale_;
    std::vector<TransitioningElement *> inserted_;
};

} // namespace composi::ui
