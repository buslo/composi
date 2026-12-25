#pragma once

#include "composi/ui/widgets.hpp"

namespace notes {

using namespace composi;
using namespace composi::ui;

constexpr Color rgb(unsigned hex,
                    double alpha = 1) {
    return {
        ((hex >> 16) & 255) / 255.0,
        ((hex >> 8) & 255) / 255.0,
        (hex & 255) / 255.0,
        alpha,
    };
}

// The defaults are the light theme.
namespace foreground {
inline ColorKey const ink{rgb(0x1f2a44)};
inline ColorKey const muted{rgb(0x68718a)};
inline ColorKey const on_ink{rgb(0xffffff)}; // on a fill with the ink color
inline ColorKey const star{rgb(0xd99a1c)};
} // namespace foreground

namespace background {
inline ColorKey const desk{rgb(0xe6eaf4)}; // the title bar and the sidebar
inline ColorKey const page{rgb(0xf7f8fc)};
inline ColorKey const card{rgb(0xffffff)};
inline ColorKey const line{rgb(0xd9deec)};
inline ColorKey const selected{rgb(0xffffff)};
inline ColorKey const hovered{rgb(0x1f2a44, 0.07)};
} // namespace background

/// Each folder has its own color, and its notes show it.
namespace folders {
inline ColorKey const ideas{rgb(0x7a55d1)};
inline ColorKey const recipes{rgb(0xcf4a3c)};
inline ColorKey const trips{rgb(0x12857a)};
} // namespace folders

extern Theme const kLight;
extern Theme const kDark;

/// Fills the width, with the content on the left.
inline constexpr Frame kLeft{
    .width = kInfinity,
    .align = {Align::Start, Align::Center},
};

/// A page with its bar. The first page has a large title, and the others have a back button with the name of the page before.
/// Each page has a line at its top. The sidebar has no line and no bar. The library adds the click, the keys, and the label for VoiceOver.
extern NavigationStyle const notebook_style;

/// The line at the top of a page, below the title bar. The style draws it, and a page without the style can use it.
Chain page_edge();

/// The rows of the sidebar.
extern ListStyle const sidebar_rows;

/// A card for each row.
extern ListStyle const card_rows;

/// The buttons in the bars, with the look of icon_button().
extern ToolbarStyle const notebook_toolbar;

extern SearchFieldStyle const notebook_search;

/// A button in the ink color.
extern ButtonStyle const ink_button;

} // namespace notes
