#pragma once

#include "composi/composition/chain.hpp"

namespace composi::ui {

/// Hides an element without the loss of its State, its scroll position, and its texts. An `if` would remove all of them:
///   Box([=] { settings(); }) | KeptAlive{.hidden = *page != Page::Settings};
/// A hidden element takes no space. It gets no click, no key, no focus, and no Shortcut, and a screen reader does not see it.
/// Its components and its effects still run. A Popover, a Sheet, and an Alert in it hide too, and come back with it.
/// It does not get the focus back. A TabView already does this for its pages.
struct KeptAlive {
    bool hidden = false;
};

Chain operator|(Chain chain, KeptAlive kept);

} // namespace composi::ui
