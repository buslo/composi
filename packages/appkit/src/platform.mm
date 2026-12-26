#include "composi/ui/platform/platform.hpp"
#include "composi/ui/settings.hpp"

#include "text.hpp"

#import <AppKit/AppKit.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <utility>

namespace composi::ui {

Color accent_color() {
    NSColor *color = [NSColor.controlAccentColor colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
    return {
        color.redComponent,
        color.greenComponent,
        color.blueComponent,
    };
}

Appearance read_system_appearance() {
    NSAppearanceName const name = [NSApplication.sharedApplication.effectiveAppearance bestMatchFromAppearancesWithNames:@[ NSAppearanceNameAqua, NSAppearanceNameDarkAqua ]];
    return [name isEqualToString:NSAppearanceNameDarkAqua] ? Appearance::Dark : Appearance::Light;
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

Shortcut back_shortcut() {
    return {.key = "["};
}

void run_after(double seconds,
               std::function<void()> task) {
    dispatch_after(
       dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(seconds * NSEC_PER_SEC)),
       dispatch_get_main_queue(),
       ^{
           task();
       });
}

std::filesystem::path app_data_folder() {
    NSURL *folder = [NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject;
    return folder.fileSystemRepresentation;
}

void announce(std::string const &text,
              bool urgent) {
    NSDictionary *info = @{
        NSAccessibilityAnnouncementKey : native_string(text),
        NSAccessibilityPriorityKey : @(urgent ? NSAccessibilityPriorityHigh : NSAccessibilityPriorityMedium),
    };
    NSWindow *window = NSApp.mainWindow;
    NSAccessibilityPostNotificationWithUserInfo(
       window != nil ? window : NSApp,
       NSAccessibilityAnnouncementRequestedNotification,
       info);
}

} // namespace composi::ui
