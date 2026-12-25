#pragma once

#include "composi/composition/chain.hpp"

/// Motion that repeats until the element goes away. It changes no State and no layout.
/// The content can only have layers, and no views.
namespace composi::ui {

/// Moves the element from the left to the right side of the element around it.
struct Slide {};
Chain operator|(Chain chain,
                Slide slide);

/// Turns the element clockwise around its center, one turn each second.
struct Turn {
    int steps = 8; // the element jumps from one step to the next one
};
Chain operator|(Chain chain,
                Turn turn);

} // namespace composi::ui
