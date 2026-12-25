#include "composi/ui/platform/platform.hpp"

#include "text.hpp"

#import <AppKit/AppKit.h>

#include <array>
#include <string>
#include <utility>

namespace composi::ui {

Color accent_color() {
    NSColor *color = [NSColor.controlAccentColor colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
    return {color.redComponent, color.greenComponent, color.blueComponent};
}

std::string shortcut_label(Shortcut const &shortcut) {
    static std::array<std::pair<std::string, char const *>, 9> const symbols{{
        {kReturnKey, "↩"},
        {kEscapeKey, "⎋"},
        {kTabKey, "⇥"},
        {kBackspaceKey, "⌫"},
        {kDeleteKey, "⌦"},
        {kLeftKey, "←"},
        {kRightKey, "→"},
        {kUpKey, "↑"},
        {kDownKey, "↓"},
    }};
    std::string key = native_string(shortcut.key).localizedUppercaseString.UTF8String;
    for (auto const &[name, symbol] : symbols) {
        if (name == shortcut.key) {
            key = symbol;
        }
    }
    return std::string(shortcut.control ? "⌃" : "") + (shortcut.option ? "⌥" : "") + (shortcut.shift ? "⇧" : "") + (shortcut.command ? "⌘" : "") + key;
}

Shortcut back_shortcut() { return {.key = "["}; }

} // namespace composi::ui
