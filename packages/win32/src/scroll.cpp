#include "scroll.hpp"

#include "app.hpp"
#include "focus.hpp"
#include "presentation.hpp"
#include "window.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace composi::ui {
namespace {

constexpr double kBarSpace = 12; // the part at the edge that takes the pointer
constexpr double kBarWidth = 6;
constexpr double kBarMargin = 3;
constexpr double kMinThumb = 24;
constexpr AnimationOptions kStep{
    .duration = 0.15,
    .curve = Curve::EaseOut,
};
constexpr AnimationOptions kFade{.duration = 0.2};

/// All live elements, on the one UI thread.
std::vector<ScrollElement *> &elements() {
    static std::vector<ScrollElement *> all;
    return all;
}

} // namespace

ScrollElement::ScrollElement(Axis axis)
    : axis_(axis) {
    wuc::Compositor const &compositor = Graphics::get().compositor();
    visual_.Clip(compositor.CreateInsetClip());
    visual_.Children().InsertAtTop(document_);
    visual_.Children().InsertAtTop(bar_);
    position_.InsertScalar(L"base", 0);
    position_.InsertScalar(L"moving", 0);
    moving_.write(
       position_,
       L"moving",
       0,
       nullptr,
       [](float) {});

    auto const move = compositor.CreateExpressionAnimation(axis == Axis::Vertical ? L"Vector3(0, -(p.base + p.moving), 0)" : L"Vector3(-(p.base + p.moving), 0, 0)");
    move.SetReferenceParameter(L"p", position_);
    document_.StartAnimation(L"Offset", move);

    auto const shape = compositor.CreateSpriteShape(bar_shape_);
    shape.FillBrush(compositor.CreateColorBrush(native(Color{0.5, 0.5, 0.5, 0.7}))); // visible on a light and on a dark window
    bar_.Shapes().Append(shape);
    bar_opacity_.write(
       bar_,
       L"Opacity",
       0,
       nullptr,
       [&](float value) {
           bar_.Opacity(value);
       });
    elements().push_back(this);
}

ScrollElement::~ScrollElement() {
    std::erase(elements(), this);
}

bool ScrollElement::request_items() {
    bool requested = false;
    for (ScrollElement *element : elements()) {
        if (element->window() == nullptr) {
            continue; // it is hidden, so it had no layout and its lazy stacks can be gone
        }
        element->reveal_items();
        double const start = element->offset_;
        double const end = start + element->along(element->viewport_);
        Visual const *focus = element->window()->focused();
        bool const has_focus = !element->lazy_.empty() && focus != nullptr && focus->is_inside(*element);
        for (Lazy const &lazy : element->lazy_) {
            layout::Element const *focused = nullptr;
            if (has_focus) {
                auto const items = lazy.stack->children();
                auto const it = std::ranges::find_if(items, [](layout::Element const *item) {
                    return FocusElement::is_in(*item);
                });
                focused = it != items.end() ? *it : nullptr;
            }
            requested |= lazy.stack->show(
               start - lazy.offset,
               end - lazy.offset,
               focused);
        }
    }
    return requested;
}

void ScrollElement::reveal_items() {
    for (Lazy const &lazy : lazy_) {
        auto const part = lazy.stack->take_reveal();
        if (!part) {
            continue;
        }
        // At an end, what is next to the list is visible too, if there is space.
        double const start = part->start <= 0 && lazy.offset + part->end <= along(viewport_) ? min_offset() : lazy.offset + part->start - placed_insets_.top;
        double const last = lazy.offset + part->end + placed_insets_.bottom - along(viewport_);
        bool const is_last = part->end >= along(lazy.stack->frame().size) - 0.5 && along(content_) - lazy.offset - part->start <= along(viewport_);
        double const end = is_last ? max_offset() : last;
        scroll_to(start < offset_ ? start : std::max(offset_, std::min(end, start)), false);
    }
}

void ScrollElement::find_lazy(layout::Element &element,
                              double offset) {
    offset += along(element.frame().origin);
    if (auto *stack = dynamic_cast<layout::LazyStackElement *>(&element)) {
        if (stack->axis() == axis_) {
            lazy_.push_back({stack, offset});
            stack->connect();
        }
    } else if (dynamic_cast<ScrollElement *>(&element) == nullptr && dynamic_cast<OverlayElement *>(&element) == nullptr) { // these have their own visible part
        for (layout::Element *child : element.children()) {
            find_lazy(*child, offset);
        }
    }
}

std::optional<double> ScrollElement::anchor() const {
    for (Lazy const &lazy : lazy_) {
        if (auto const start = lazy.stack->anchor()) {
            return lazy.offset + *start;
        }
    }
    return std::nullopt;
}

double ScrollElement::max_offset() const {
    return std::max(min_offset(), along(content_) + placed_insets_.bottom - along(viewport_));
}

Proposal ScrollElement::space_for_content(Proposal proposal) const {
    return axis_ == Axis::Vertical ? Proposal{proposal.width, std::nullopt} : Proposal{std::nullopt, proposal.height};
}

Size ScrollElement::pick_size(Proposal proposal) {
    if (axis_ == Axis::Horizontal) {
        Size const content = children()[0]->measure(space_for_content(proposal));
        return {
            proposal.width.value_or(content.width),
            std::min(content.height, proposal.height.value_or(content.height)),
        };
    }
    if (proposal.width && proposal.height) {
        return {*proposal.width, *proposal.height};
    }
    Size const content = children()[0]->measure(space_for_content(proposal));
    return {
        proposal.width.value_or(content.width),
        proposal.height.value_or(content.height + insets.top + insets.bottom),
    };
}

void ScrollElement::place_children(Proposal,
                                   Size size) {
    follow_end_ = start == Align::End && is_at_end(); // before the new sizes, because they move the end
    Proposal const space = space_for_content(size);
    double const length = along(children()[0]->measure(space));
    // Content that is too short for a scroll goes to its start side.
    double const visible = along(size) - insets.top - insets.bottom;
    double const offset = aligned(
       start,
       std::max(visible, length),
       length);
    children()[0]->place(axis_ == Axis::Vertical ? Point{0, offset} : Point{offset, 0}, space);
    lazy_.clear();
    find_lazy(*children()[0], 0);
}

void ScrollElement::placed(Motion) {
    bool const vertical = axis_ == Axis::Vertical;
    Size const viewport = rect().size;
    Size const child = children()[0]->frame().size;
    Size const content = vertical ? Size{viewport.width, std::max(viewport.height - insets.top - insets.bottom, child.height)}
                                  : Size{std::max(viewport.width, child.width), viewport.height};
    double const kept = anchor().value_or(offset_);
    if (viewport == viewport_ && content == content_ && insets == placed_insets_ && std::abs(kept - offset_) < 0.5 && last_scale_ == scale()) {
        return; // a scroll that moves now continues
    }
    bool const at_start = offset_ <= min_offset();
    viewport_ = viewport;
    content_ = content;
    placed_insets_ = insets;
    bool const new_scale = last_scale_ != scale();
    last_scale_ = scale();
    if (follow_end_ || at_start || new_scale) {
        offset_ = kInfinity; // so that the next call always writes
        scroll_to(follow_end_ ? kInfinity : at_start ? min_offset()
                                                     : kept,
                  false);
    } else {
        shift(kept - offset_);
        if (double const allowed = std::clamp(
               offset_,
               min_offset(),
               max_offset());
            allowed != offset_) {
            scroll_to(allowed, false);
        }
    }
    place_bar();
}

void ScrollElement::shift(double distance) {
    distance = std::round(distance * scale()) / scale();
    offset_ += distance;
    base_ += pixels(distance);
    position_.InsertScalar(L"base", base_);
}

void ScrollElement::scroll_to(double offset,
                              bool smooth) {
    offset = std::round(std::clamp(offset, min_offset(), max_offset()) * scale()) / scale();
    if (offset == offset_) {
        return;
    }
    offset_ = offset;
    moving_.write(
       position_,
       L"moving",
       pixels(offset) - base_,
       smooth && motion_is_on() ? &kStep : nullptr,
       [&](float value) {
           position_.InsertScalar(L"moving", value);
       });
    if (App *app = App::current(); app != nullptr && window() != nullptr) {
        app->scrolled(*window());
    }
}

void ScrollElement::reveal(Rect const &rect_in_window) {
    Rect const own = Visual::rect_in_window();
    double const start = along(rect_in_window.origin) - along(own.origin);
    double const end = start + along(rect_in_window.size);
    double const last = along(viewport_) - placed_insets_.bottom;
    if (start < placed_insets_.top) {
        scroll_to(offset_ + start - placed_insets_.top - 8, true);
    } else if (end > last) {
        scroll_to(offset_ + std::min(end - last + 8, start - placed_insets_.top), true);
    }
}

bool ScrollElement::wheel(Point distance,
                          bool smooth) {
    // A scroll in the other direction goes to the scroll around this one, and so does one past the end.
    double const step = along(distance);
    if (step == 0 || std::abs(step) < std::abs(axis_ == Axis::Vertical ? distance.x : distance.y)) {
        return false;
    }
    double const before = offset_;
    scroll_to(offset_ + step, smooth);
    return offset_ != before;
}

std::optional<ScrollElement::Thumb> ScrollElement::thumb() const {
    double const range = max_offset() - min_offset();
    double const track = along(viewport_) - placed_insets_.top - placed_insets_.bottom - 2 * kBarMargin;
    if (range < 1 || track < kMinThumb) {
        return std::nullopt;
    }
    double const length = std::clamp(
       track * track / (track + range),
       kMinThumb,
       track);
    double const per_point = (track - length) / range;
    return Thumb{
        placed_insets_.top + kBarMargin + (offset_ - min_offset()) * per_point,
        length,
        per_point,
    };
}

void ScrollElement::place_bar() {
    auto const part = thumb();
    bar_.IsVisible(part.has_value());
    if (!part) {
        return;
    }
    bool const vertical = axis_ == Axis::Vertical;
    float2 const size = vertical ? float2{pixels(kBarWidth), pixels(part->length)} : float2{pixels(part->length), pixels(kBarWidth)};
    bar_.Size(size);
    bar_shape_.Size(size);
    bar_shape_.CornerRadius({pixels(kBarWidth / 2), pixels(kBarWidth / 2)});
    // It moves with the document, so it needs no work during a scroll.
    auto const move = Graphics::get().compositor().CreateExpressionAnimation(vertical ? L"Vector3(across, start + (p.base + p.moving) * factor, 0)" : L"Vector3(start + (p.base + p.moving) * factor, across, 0)");
    move.SetReferenceParameter(L"p", position_);
    move.SetScalarParameter(L"across", pixels(across(viewport_) - kBarWidth - kBarMargin));
    move.SetScalarParameter(L"start", pixels(part->start - offset_ * part->per_point));
    move.SetScalarParameter(L"factor", static_cast<float>(part->per_point));
    bar_.StartAnimation(L"Offset", move);
}

bool ScrollElement::covers_content(Point at) const {
    return across(at) >= across(viewport_) - kBarSpace && contains({{}, viewport_}, at) && thumb().has_value();
}

bool ScrollElement::press(Pointer const &pointer) {
    auto const part = thumb();
    if (!part || !covers_content(pointer.at)) {
        return false;
    }
    double const place = along(pointer.at) - part->start;
    if (place >= 0 && place < part->length) {
        grab_ = place;
    } else {
        scroll_to(offset_ + (place < 0 ? -1 : 1) * along(viewport_) * 0.9, true);
    }
    return true;
}

void ScrollElement::drag(Pointer const &pointer) {
    if (auto const part = thumb(); part && grab_) {
        scroll_to(offset_ + (along(pointer.at) - *grab_ - part->start) / part->per_point, false);
    }
}

void ScrollElement::update_bars(WindowElement const &window,
                                std::optional<Point> pointer) {
    for (ScrollElement *element : elements()) {
        if (element->window() == &window) {
            bool const visible = element->grab_ || (pointer && contains(element->visible_rect(), *pointer) && !OverlayElement::covers(*element));
            element->bar_opacity_.write(
               element->bar_,
               L"Opacity",
               visible ? 1 : 0,
               &kFade,
               [&](float value) {
                   element->bar_.Opacity(value);
               });
        }
    }
}

} // namespace composi::ui
