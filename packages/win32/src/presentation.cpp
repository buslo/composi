#include "presentation.hpp"

#include "composi/ui/platform/component.hpp"
#include "window.hpp"

#include "composi/ui/widgets.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

/// All live elements, on the one UI thread, in the order in which they opened.
std::vector<OverlayElement *> &elements() {
    static std::vector<OverlayElement *> all;
    return all;
}

/// The ones that get the focus back.
std::vector<std::weak_ptr<Visual *>> &lost_focus() {
    static std::vector<std::weak_ptr<Visual *>> all;
    return all;
}

Visual *get(std::weak_ptr<Visual *> const &weak) {
    auto const pointer = weak.lock();
    return pointer ? *pointer : nullptr;
}

void collect(layout::Element const &element, std::vector<std::pair<OverlayElement *, AnchorElement *>> &found) {
    for (layout::Element *child : element.children()) {
        if (auto *overlay = dynamic_cast<OverlayElement *>(child)) {
            found.emplace_back(overlay, const_cast<AnchorElement *>(static_cast<AnchorElement const *>(&element)));
        }
        collect(*child, found);
    }
}

Visual *first_visual(layout::Element &element) {
    if (auto *visual = dynamic_cast<Visual *>(&element)) {
        return visual;
    }
    for (layout::Element *child : element.children()) {
        if (Visual *found = first_visual(*child)) {
            return found;
        }
    }
    return nullptr;
}

} // namespace

OverlayElement::OverlayElement(OverlayKind kind) : kind_(kind) {
    static std::size_t count = 0;
    number_ = ++count;
    if (kind == OverlayKind::Dialog) {
        visual_.Brush(Graphics::get().compositor().CreateColorBrush(native(Color{0, 0, 0, 0.3})));
    }
    elements().push_back(this);
}

OverlayElement::~OverlayElement() {
    std::erase(elements(), this);
    lost_focus().push_back(old_focus_);
}

/// The dark background only fades, and the panel in front of it also changes its size a little.
/// A menu opens at once.
void OverlayElement::animate_in_once() {
    if (!std::exchange(is_inserted, false) || is_menu() || !can_animate(*this)) {
        return;
    }
    AnimationOptions const options{.duration = 0.15, .curve = Curve::EaseOut};
    animate_in(visual_, {.animation = options}, {}, scale());
    if (Visual const *panel = first_visual(*children()[0])) {
        float2 const size{pixels(panel->rect().size.width), pixels(panel->rect().size.height)};
        animate_in(panel->visual(), {.opacity = 1, .scale = 0.95, .animation = options}, size, scale());
    }
}

double OverlayElement::start_exit() {
    Transition const fade{.animation = {.duration = 0.12, .curve = Curve::EaseOut}};
    animate_out(visual_, fade, {}, scale());
    return fade.animation.duration;
}

std::vector<OverlayElement *> OverlayElement::find_all(layout::Element const &element) {
    std::vector<std::pair<OverlayElement *, AnchorElement *>> found;
    collect(element, found);
    std::vector<OverlayElement *> overlays;
    for (auto const &[overlay, anchor] : found) {
        overlay->anchor_ = anchor;
        overlays.push_back(overlay);
    }
    std::ranges::sort(overlays, {}, &OverlayElement::number_);
    return overlays;
}

OverlayElement *OverlayElement::front(WindowElement const &window) {
    auto const found = std::ranges::find_if(elements().rbegin(), elements().rend(), [&](OverlayElement const *overlay) { return overlay->window() == &window; });
    return found != elements().rend() ? *found : nullptr;
}

bool OverlayElement::covers(Visual const &visual) {
    OverlayElement const *overlay = visual.window() != nullptr ? front(*visual.window()) : nullptr;
    return overlay != nullptr && !visual.is_inside(*overlay);
}

void OverlayElement::move_focus() {
    auto const all_lost = std::exchange(lost_focus(), {});
    for (auto const &lost : all_lost) {
        Visual *visual = get(lost);
        // Only if the focus went away with the overlay.
        if (visual != nullptr && visual->window() != nullptr && visual->window()->focused() == nullptr) {
            visual->window()->set_focus(visual);
        }
    }
    for (OverlayElement *element : elements()) {
        if (element->window() == nullptr || std::exchange(element->has_focus_, true)) {
            continue;
        }
        WindowElement &window = *element->window();
        if (window.focused() != nullptr) {
            element->old_focus_ = window.focused()->weak();
        }
        for (auto const &lost : all_lost) { // a menu item can close its menu and open a dialog in one step
            if (Visual const *visual = get(lost); element->old_focus_.expired() && visual != nullptr && visual->window() == &window) {
                element->old_focus_ = lost;
            }
        }
        Visual *first = window.first_tab_stop(*element);
        window.set_focus(first != nullptr ? first : element);
    }
}

bool OverlayElement::escape(WindowElement const &window) {
    OverlayElement const *overlay = front(window);
    if (overlay == nullptr || overlay->kind_ == OverlayKind::Dialog) {
        return false;
    }
    overlay->dismiss();
    return true;
}

/// A click outside of a menu also closes the menus behind it, up to the one that has the click.
bool OverlayElement::press(Pointer const &pointer) {
    if (kind_ == OverlayKind::Dialog || has_in_panel(pointer.at)) {
        return true;
    }
    dismiss();
    if (kind_ != OverlayKind::SubMenu) {
        return true;
    }
    auto const self = std::ranges::find(elements(), this);
    for (auto it = std::make_reverse_iterator(self); it != elements().rend(); ++it) {
        OverlayElement const &behind = **it;
        if (behind.window() != window()) {
            continue;
        }
        if (!behind.is_menu() || behind.has_in_panel(pointer.at)) {
            return true;
        }
        behind.dismiss();
        if (behind.kind_ == OverlayKind::Menu) {
            return true; // the first level
        }
    }
    return true;
}

void OverlayElement::update_layout(Size window) {
    anchor_frame_ = anchor_->rect_in_window();
    if (anchor_point) {
        anchor_frame_ = {anchor_frame_.origin + *anchor_point, {}};
    }
    layout::Element::place({}, window);
}

void OverlayElement::place_children(layout::Proposal, Size size) { place_panel(kind_, *children()[0], anchor_frame_, size); }

namespace {

struct OverlayNode : layout::LayoutNode {
    OverlayKind kind;
    std::function<void(bool)> write;
    std::optional<Point> at;
    NodeBuilder content;

    OverlayNode(OverlayKind k, std::function<void(bool)> w, std::optional<Point> p, NodeBuilder c) : kind(k), write(std::move(w)), at(p), content(std::move(c)) {}

    NodeList build_content() const override { return overlay_panel(kind, content); }
    std::size_t identity_salt() const override { return content.identity() ^ static_cast<std::size_t>(kind); }
    std::unique_ptr<layout::Element> make_element() const override { return std::make_unique<OverlayElement>(kind); }
    void update(layout::Element &element) const override {
        auto &overlay = static_cast<OverlayElement &>(element);
        overlay.dismiss = [write = write] { write(false); };
        overlay.anchor_point = at;
    }
};

struct AnchorNode : layout::WrapperNode {
    NodePtr overlay; // null while it is closed
    AnchorNode(NodePtr node, NodePtr o) : WrapperNode(std::move(node)), overlay(std::move(o)) {}
    NodeList build_content() const override { return overlay ? NodeList{wrapped, overlay} : NodeList{wrapped}; }
    std::unique_ptr<layout::Element> make_element() const override { return std::make_unique<AnchorElement>(); }
};

} // namespace

Chain present(Chain chain, OverlayKind kind, StateFlag open, NodeBuilder content, std::function<std::optional<Point>()> at) {
    return component_around(std::move(chain), [=](NodePtr const &wrapped) {
        NodePtr overlay = open.read() ? std::make_shared<OverlayNode>(kind, open.write, at ? at() : std::nullopt, content) : nullptr;
        BuildContext::emit(std::make_shared<AnchorNode>(wrapped, std::move(overlay)));
    });
}

} // namespace composi::ui
