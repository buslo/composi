#include "placer.hpp"

#include "animated.hpp"
#include "kept_alive.hpp"
#include "presentation.hpp"
#include "window.hpp"

#include "composi/layout/lazy_stack.hpp"

#include <cmath>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

/// Takes everything inside a hidden element out of the window. `focus` becomes the one that had the focus.
void leave_window(layout::Element const &element,
                  std::weak_ptr<Visual *> &focus) {
    for (layout::Element *child : element.all_children()) {
        if (auto *overlay = dynamic_cast<OverlayElement *>(child)) {
            std::weak_ptr<Visual *> own; // an overlay finds its first input again
            overlay->leave_window();
            leave_window(*child, own);
            continue;
        }
        if (auto *visual = dynamic_cast<Visual *>(child)) {
            if (visual->window() != nullptr && visual->window()->focused() == visual) {
                focus = visual->weak();
            }
            visual->leave_window();
        }
        leave_window(*child, focus);
    }
}

/// Draws an element that was hidden, because it did not get the changes of the colors.
void redraw(layout::Element const &element) {
    for (layout::Element *child : element.children()) {
        if (auto *visual = dynamic_cast<Visual *>(child); visual != nullptr && visual->window() != nullptr) {
            visual->redraw();
        }
        redraw(*child);
    }
}

} // namespace

Placer::Placer(WindowElement &window)
    : window_(window),
      scale_(window.scale()) {}

Rect Placer::on_pixels(Point origin,
                       Size size) const {
    auto const snap = [this](double value) {
        return std::round(value * scale_) / scale_;
    };
    Point const start{snap(origin.x), snap(origin.y)};
    return {start, {snap(origin.x + size.width) - start.x, snap(origin.y + size.height) - start.y}};
}

void Placer::place_all(layout::Element const &element,
                       Point origin,
                       Visual *parent,
                       std::vector<wuc::Visual> front,
                       Motion motion) {
    std::vector<wuc::Visual> shown;
    place(
       element,
       origin,
       parent,
       shown,
       motion);
    shown.insert(
       shown.end(),
       std::make_move_iterator(front.begin()),
       std::make_move_iterator(front.end()));
    (parent != nullptr ? parent->shown_children() : window_.shown_children()).set(std::move(shown));
}

void Placer::place(layout::Element const &element,
                   Point origin,
                   Visual *parent,
                   std::vector<wuc::Visual> &shown,
                   Motion motion) {
    for (layout::Element *child : element.children()) {
        if (dynamic_cast<OverlayElement const *>(child) != nullptr) {
            continue; // the window places it in front of everything
        }
        auto *kept = dynamic_cast<KeptAlivePart *>(child);
        bool const changed = kept != nullptr && kept->take_change();
        if (child->is_hidden()) {
            if (changed) {
                kept->focus.reset();
                kept->start_hide();
                leave_window(*child, kept->focus);
                kept->leave_window();
            }
            continue;
        }
        Point const at = origin + child->frame().origin;
        auto *visual = dynamic_cast<Visual *>(child);
        if (visual == nullptr) {
            if (auto const *stack = dynamic_cast<layout::LazyStackElement const *>(child); stack != nullptr && !stack->is_connected()) {
                throw std::logic_error("composi: a LazyColumn needs a vertical Scroll around it, and a LazyRow needs a horizontal one");
            }
            auto *animated = dynamic_cast<AnimatedElement *>(child);
            std::optional<AnimationOptions> const own = animated != nullptr ? animated->take() : std::nullopt;
            place(
               *child,
               at,
               parent,
               shown,
               own ? &*own : motion);
            continue;
        }
        bool const was_leaving = changed && (parent != nullptr ? parent->shown_children() : window_.shown_children()).stop_leaving(visual->visual());
        Rect const rect = on_pixels(at, child->frame().size);
        visual->place(
           window_,
           parent,
           rect,
           scale_,
           motion);
        shown.push_back(visual->visual());
        if (!child->children().empty()) {
            place_all(
               *child,
               at - rect.origin,
               visual,
               {},
               motion);
        }
        if (changed) {
            redraw(*child);
            kept->come_back(was_leaving);
            OverlayElement::give_back_focus(std::exchange(kept->focus, {}));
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
