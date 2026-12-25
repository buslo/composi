#pragma once

#include "composi/ui/widgets.hpp"

#include <array>

namespace mail {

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

inline constexpr Color kWhite = rgb(0xffffff);
inline constexpr Color kAccent = rgb(0x0f766e);
inline constexpr Color kStar = rgb(0xe0a030);
inline constexpr Color kProblem = rgb(0xd4553f); // the text of an error

/// One for each avatar.
inline constexpr std::array<Color, 5> kAvatarColors{
    kAccent,
    rgb(0xb4533c),
    rgb(0x5b6abf),
    rgb(0x8a6a1f),
    rgb(0x8c4a7d),
};

// The defaults are the light theme.
namespace styles::foreground {
inline ColorKey const primary{rgb(0x2c3836)};
inline ColorKey const muted{rgb(0x71807c)};
inline ColorKey const accent{rgb(0x0f766e)};
} // namespace styles::foreground

namespace styles::background {
inline ColorKey const sidebar{rgb(0xdfe8e3)};
inline ColorKey const list{rgb(0xedf2ee)};
inline ColorKey const paper{rgb(0xfcfcf8)};
inline ColorKey const field{rgb(0xdde6e1)};
inline ColorKey const selected{rgb(0x0f766e, 0.18)};
inline ColorKey const hovered{rgb(0x0f766e, 0.08)};
inline ColorKey const line{rgb(0xccd8d2)};
} // namespace styles::background

namespace foreground = styles::foreground;
namespace background = styles::background;

/// Fills the width, with the content on the left.
inline constexpr Frame kLeft{
    .width = kInfinity,
    .align = {Align::Start, Align::Center},
};

extern Theme const kLight;
extern Theme const kDark;

/// The rows of the sidebar.
extern ListStyle const folder_rows;

/// A card for each message.
extern ListStyle const mail_rows;

/// The buttons in the bars, with the look of icon_button().
extern ToolbarStyle const mail_toolbar;

extern SearchFieldStyle const mail_search;

} // namespace mail
