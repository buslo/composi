#pragma once

#include "compose/layout/element.hpp"
#include "compose/layout/geometry.hpp"

namespace compose::layout {

/// The element of Box(), and of the root.
class BoxElement : public Element {
public:
    Alignment align;

protected:
    Size pick_size(Proposal proposal) override;
    void place_children(Proposal proposal, Size size) override;
};

} // namespace compose::layout
