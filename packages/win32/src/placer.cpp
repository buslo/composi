#include "placer.hpp"

#include "animated.hpp"
#include "presentation.hpp"
#include "window.hpp"

#include "composi/layout/lazy_stack.hpp"

#include <cmath>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace composi::ui {

Placer::Placer(WindowElement &window) : window_(window), scale_(window.scale()) {}

Rect Placer::on_pixels(Point origin, Size size) const {
    auto const snap = [this](double value) { return std::round(value * scale_) / scale_; };
    Point const start{snap(origin.x), snap(origin.y)};
    return {start, {snap(origin.x + size.width) - start.x, snap(origin.y + size.height) - start.y}};
}

void Placer::place_all(layout::Element const &element, Point origin, Visual *parent, std::vector<wuc::Visual> front, Motion motion) {
    std::vector<wuc::Visual> shown;
    place(element, origin, parent, shown, motion);
    shown.insert(shown.end(), std::make_move_iterator(front.begin()), std::make_move_iterator(front.end()));
    (parent != nullptr ? parent->shown_children() : window_.shown_children()).set(std::move(shown));
}

void Placer::place(layout::Element const &element, Point origin, Visual *parent, std::vector<wuc::Visual> &shown, Motion motion) {
    for (layout::Element *child : element.children()) {
        if (dynamic_cast<OverlayElement const *>(child) != nullptr) {
            continue; // the window places it in front of everything
        }
        Point const at = origin + child->frame().origin;
        auto *visual = dynamic_cast<Visual *>(child);
        if (visual == nullptr) {
            if (auto const *stack = dynamic_cast<layout::LazyStackElement const *>(child); stack != nullptr && !stack->is_connected()) {
                throw std::logic_error("composi: a LazyColumn needs a vertical Scroll around it, and a LazyRow needs a horizontal one");
            }
            auto *animated = dynamic_cast<AnimatedElement *>(child);
            std::optional<AnimationOptions> const own = animated != nullptr ? animated->take() : std::nullopt;
            place(*child, at, parent, shown, own ? &*own : motion);
            continue;
        }
        Rect const rect = on_pixels(at, child->frame().size);
        visual->place(window_, parent, rect, scale_, motion);
        shown.push_back(visual->visual());
        if (!child->children().empty()) {
            place_all(*child, at - rect.origin, visual, {}, motion);
        }
        if (auto *transitioning = dynamic_cast<TransitioningElement *>(child); transitioning != nullptr && transitioning->is_inserted) {
            inserted_.push_back(transitioning);
        }
    }
}

void Placer::animate_in() const {
    for (TransitioningElement *element : inserted_) {
        element->animate_in_once();
    }
}

} // namespace composi::ui
