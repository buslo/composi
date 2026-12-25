#include "safe_area.hpp"

#include "window.hpp"

#include <optional>
#include <stdexcept>

namespace composi::ui {

SafeArea &SafeAreaInsetElement::inner() const {
    auto *area = dynamic_cast<SafeArea *>(children()[0]);
    if (area == nullptr || !area->accepts_insets()) {
        throw std::logic_error("SafeAreaInset must come directly after a vertical Scroll, or after another SafeAreaInset");
    }
    return *area;
}

double SafeAreaInsetElement::inset(std::optional<double> width) {
    double const own = children().size() > 1 ? children()[1]->measure({width, std::nullopt}).height : length;
    Insets all = insets;
    (edge == Edge::Top ? all.top : all.bottom) += own;
    inner().insets = all;
    return own;
}

Size SafeAreaInsetElement::pick_size(Proposal proposal) {
    inset(proposal.width);
    return children()[0]->measure(proposal);
}

void SafeAreaInsetElement::place_children(Proposal proposal,
                                          Size size) {
    double const own = inset(size.width);
    children()[0]->place({}, proposal);
    if (children().size() > 1) {
        children()[1]->place(
           {0, edge == Edge::Top ? insets.top : size.height - insets.bottom - own},
           {size.width, std::nullopt});
        static_cast<BarElement *>(children()[1])->scroll = &scroll();
    }
}

bool BarElement::covers(Visual const &visual,
                        Point pointer) {
    for (Visual const *hit = visual.window()->hit(pointer); hit != nullptr; hit = hit->parent()) {
        auto const *bar = dynamic_cast<BarElement const *>(hit);
        if (bar != nullptr && bar->scroll != nullptr && visual.is_inside(*bar->scroll)) {
            return true;
        }
    }
    return false;
}

} // namespace composi::ui
