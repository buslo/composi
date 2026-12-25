#pragma once

#include "composi/layout/geometry.hpp"

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"

namespace composi::layout {

/// `spacing` goes between two children. `align` places a child across the direction of the stack.
struct Stack {
    double spacing = 0;
    Align align = Align::Center;
};

/// Puts the children side by side: `Row({.spacing = 8}, [=] { ... })`.
Chain Row(NodeBuilder content);
Chain Row(Stack options,
          NodeBuilder content);

/// Puts the children below each other.
Chain Column(NodeBuilder content);
Chain Column(Stack options,
             NodeBuilder content);

/// Puts the children on top of each other. The last child is in front. The size is that of the largest child.
Chain Box(NodeBuilder content);
Chain Box(Alignment align,
          NodeBuilder content);

/// Takes the space that the other children of a Row or a Column leave.
Chain Spacer();

} // namespace composi::layout
