#pragma once

#include "composi/composition/chain.hpp"
#include "composi/ui/animation.hpp"

#include <optional>

namespace composi::ui {

/// Hides an element without the loss of its State, its scroll position, and its texts. An `if` would remove all of them:
///   Box([=] { settings(); }) | KeptAlive{.hidden = *page != Page::Settings};
/// A hidden element takes no space. It gets no click, no key, no focus, and no Shortcut, and a screen reader does not see it.
/// Its components and its effects still run. A Popover, a Sheet, and an Alert in it hide too, and come back with it.
/// An input that had the focus gets it back, if nothing else has it then. A TabView and a NavigationStack already do this.
struct KeptAlive {
    bool hidden = false;

    /// The motion of a change of `hidden`: `exit` when it hides, and `enter` when it comes back. Without a value, it changes at once.
    /// During its way out, it already takes no space, no click, and no key.
    std::optional<AsymmetricTransition> transition = {};
};

Chain operator|(Chain chain,
                KeptAlive kept);

} // namespace composi::ui
