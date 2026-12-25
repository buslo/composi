#pragma once

#include "composi/layout/element.hpp"
#include "composi/layout/geometry.hpp"

namespace composi::layout {

/// The element of Box(), and of the root.
class BoxElement : public Element {
public:
    Alignment align;

protected:
    Size pick_size(Proposal proposal) override;
    void place_children(Proposal proposal,
                        Size size) override;
};

} // namespace composi::layout
