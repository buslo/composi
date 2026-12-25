#include "visual.hpp"

#include "window.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

/// The smallest distance between the starts, the centers, and the ends of two ranges.
/// A text in the center thus stays there when it gets another length, and a text at the start does too.
double aligned_distance(double old_start,
                        double old_length,
                        double start,
                        double length) {
    double const at_start = old_start - start;
    double const at_end = at_start + old_length - length;
    return std::ranges::min(
       {
           at_start,
           (at_start + at_end) / 2,
           at_end,
       },
       {},
       [](double value) {
           return std::abs(value);
       });
}

} // namespace

Rect intersection(Rect const &a,
                  Rect const &b) {
    double const left = std::max(a.origin.x, b.origin.x);
    double const top = std::max(a.origin.y, b.origin.y);
    double const right = std::min(a.origin.x + a.size.width, b.origin.x + b.size.width);
    double const bottom = std::min(a.origin.y + a.size.height, b.origin.y + b.size.height);
    return {{left, top}, {std::max(0.0, right - left), std::max(0.0, bottom - top)}};
}

void ShownChildren::set(std::vector<wuc::Visual> next) {
    for (std::size_t i = 0; i < shown_.size() && !leaving_.empty(); ++i) {
        if (std::ranges::contains(leaving_, shown_[i])) {
            next.insert(
               next.begin() + static_cast<std::ptrdiff_t>(std::min(i, next.size())),
               shown_[i]);
        }
    }
    if (next == shown_) {
        return;
    }
    auto const children = container_.Children();
    std::vector<void *> wanted;
    wanted.reserve(next.size());
    for (wuc::Visual const &visual : next) {
        wanted.push_back(winrt::get_abi(visual));
    }
    std::ranges::sort(wanted);
    std::vector<wuc::Visual> old;
    for (wuc::Visual const &visual : shown_) {
        if (std::ranges::binary_search(wanted, winrt::get_abi(visual))) {
            old.push_back(visual);
        } else {
            children.Remove(visual);
        }
    }
    // Most lists only get or lose some entries, so the others stay where they are.
    std::size_t kept = 0;
    wuc::Visual before{nullptr};
    for (wuc::Visual const &visual : next) {
        if (kept < old.size() && old[kept] == visual) {
            ++kept;
        } else {
            if (auto const moved = std::find(
                   old.begin() + static_cast<std::ptrdiff_t>(kept),
                   old.end(),
                   visual);
                moved != old.end()) {
                children.Remove(visual);
                old.erase(moved);
            } else if (visual.Parent() != nullptr) {
                visual.Parent().Children().Remove(visual);
            }
            if (before != nullptr) {
                children.InsertAbove(visual, before);
            } else {
                children.InsertAtBottom(visual);
            }
        }
        before = visual;
    }
    shown_ = std::move(next);
}

void ShownChildren::leave(wuc::Visual const &visual) {
    leaving_.push_back(visual);
}

void ShownChildren::remove_leaving(wuc::Visual const &visual) {
    // A hidden element can be back.
    if (std::erase(leaving_, visual) > 0 && std::erase(shown_, visual) > 0) {
        container_.Children().Remove(visual);
    }
}

Visual::~Visual() {
    if (window_ != nullptr) {
        window_->forget(*this);
    }
}

void Visual::leave_window() {
    if (window_ != nullptr) {
        window_->release(*this);
        window_ = nullptr;
        parent_ = nullptr;
        left_window();
    }
}

ShownChildren &Visual::shown_children() {
    wuc::ContainerVisual const container = content();
    if (children_ == nullptr || children_of_ != container) {
        if (children_ != nullptr) {
            children_->set({}); // they move to the new container
        }
        children_ = std::make_unique<ShownChildren>(container);
        children_of_ = container;
    }
    return *children_;
}

void Visual::place(WindowElement &window,
                   Visual *parent,
                   Rect const &rect,
                   double scale,
                   Motion motion) {
    wuc::Visual const now = visual();
    bool const is_new = placed_ != now;
    if (is_new) {
        placed_ = now;
        offset_ = {};
        size_ = {};
    }
    Rect const old = std::exchange(rect_, rect);
    window_ = &window;
    parent_ = parent;
    if (scale != std::exchange(scale_, scale) || is_new) {
        motion = nullptr;
    }

    float3 const at{
        pixels(rect.origin.x - bleed()),
        pixels(rect.origin.y - bleed()),
        0,
    };
    float2 const size{
        pixels(rect.size.width + 2 * bleed()),
        pixels(rect.size.height + 2 * bleed()),
    };
    std::optional<float3> from;
    Motion offset_motion = motion;
    if (motion != nullptr && keeps_alignment() && old.size != rect.size) {
        if (old.size.width <= 0 || old.size.height <= 0) {
            offset_motion = nullptr; // an empty text was not visible
        } else {
            from = at + float3{pixels(aligned_distance(old.origin.x, old.size.width, rect.origin.x, rect.size.width)), pixels(aligned_distance(old.origin.y, old.size.height, rect.origin.y, rect.size.height)), 0};
        }
    }
    offset_.write(
       now,
       L"Offset",
       at,
       offset_motion,
       [&](float3 value) {
           now.Offset(value);
       },
       from);
    size_.write(
       now,
       L"Size",
       size,
       can_resize() ? motion : nullptr,
       [&](float2 value) {
           now.Size(value);
       });
    placed(motion);
}

Rect Visual::rect_in_window() const {
    Rect result = rect_;
    for (Visual const *outer = parent_; outer != nullptr; outer = outer->parent_) {
        result.origin = result.origin + outer->content_offset() + outer->rect_.origin;
    }
    return result;
}

Rect Visual::visible_rect() const {
    Rect result = rect_;
    for (Visual const *outer = parent_; outer != nullptr; outer = outer->parent_) {
        result.origin = result.origin + outer->content_offset();
        if (outer->cuts_content()) {
            result = intersection(result, {{}, outer->rect_.size});
        }
        result.origin = result.origin + outer->rect_.origin;
    }
    return result;
}

bool Visual::is_inside(Visual const &outer) const {
    Visual const *found = this;
    while (found != nullptr && found != &outer) {
        found = found->parent_;
    }
    return found != nullptr;
}

Surface::Surface()
    : surface_(Graphics::get().make_surface()) {
    wuc::Compositor const &compositor = Graphics::get().compositor();
    brush_ = compositor.CreateSurfaceBrush(surface_);
    brush_.Stretch(wuc::CompositionStretch::None);
    brush_.HorizontalAlignmentRatio(0);
    brush_.VerticalAlignmentRatio(0);
    sprite_ = compositor.CreateSpriteVisual();
    sprite_.Brush(brush_);
}

void Surface::draw(SIZE pixels,
                   std::function<void(ID2D1DeviceContext5 &)> const &paint) {
    Graphics::get().draw(
       surface_,
       pixels,
       paint);
}

} // namespace composi::ui
