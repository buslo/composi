#pragma once

#include "composi/ui/widgets.hpp"

namespace chat {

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

// These colors are the same in each theme.
inline constexpr Color kWhite = rgb(0xffffff);
inline constexpr Color kAccent = rgb(0x5865f2);
inline constexpr Color kRed = rgb(0xf23f42);
inline constexpr Color kGreen = rgb(0x23a55a);
inline constexpr Color kYellow = rgb(0xf0b232);
inline constexpr Color kOffline = rgb(0x949ba4);
inline constexpr Color kAccentFill = rgb(0x5865f2, 0.3);
inline constexpr Color kRedFill = rgb(0xf23f42, 0.25);

// The persons and the servers.
inline constexpr Color kPink = rgb(0xeb459e);
inline constexpr Color kOrange = rgb(0xe67e22);
inline constexpr Color kTeal = rgb(0x1abc9c);
inline constexpr Color kBlue = rgb(0x3498db);
inline constexpr Color kPurple = rgb(0x9b59b6);
inline constexpr Color kGray = rgb(0x95a5a6);

// The defaults are the dark theme.
namespace styles::foreground {
inline ColorKey const primary{rgb(0xdbdee1)};
inline ColorKey const strong{kWhite};
inline ColorKey const muted{rgb(0x949ba4)};
} // namespace styles::foreground

namespace styles::background {
inline ColorKey const rail{rgb(0x1e1f22)};
inline PaintKey const sidebar{Material{
    .kind = MaterialKind::Sidebar,
    .appearance = Appearance::Dark,
}};
inline ColorKey const panel{rgb(0x232428)};
inline ColorKey const chat{rgb(0x313338)};
inline PaintKey const bar{Material{
    .kind = MaterialKind::Header,
    .blend = Blend::WithinWindow,
    .appearance = Appearance::Dark,
}}; // the messages scroll behind it
inline ColorKey const field{rgb(0x383a40)};
inline ColorKey const chip{rgb(0x2b2d31)};
inline ColorKey const selected{rgb(0x7f8590, 0.35)};
inline ColorKey const hovered{rgb(0x7f8590, 0.18)};
inline ColorKey const line{rgb(0x3f4147)};
} // namespace styles::background

namespace foreground = styles::foreground;
namespace background = styles::background;

/// Fills the width, with the content on the left.
inline constexpr Frame kLeft{
    .width = kInfinity,
    .align = {Align::Start, Align::Center},
};

extern Theme const kDark;
extern Theme const kLight;

} // namespace chat
