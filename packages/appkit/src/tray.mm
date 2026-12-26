#include "tray.hpp"

#include "image.hpp"
#include "text.hpp"

#include "composi/layout/node.hpp"

#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>

@interface ComposiTrayTarget : NSObject
@property(nonatomic) composi::ui::TrayIconElement *element; // null after the element is gone
@end

@implementation ComposiTrayTarget

/// Only VoiceOver uses this, because the element handles the mouse itself.
- (void)click:(id)__unused sender {
    if (_element == nullptr) {
        return;
    }
    _element->clicked(false);
}

@end

namespace composi::ui {
namespace {

constexpr double kIconHeight = 18; // the usual one in a menu bar
constexpr double kHighlightHeight = 24;

/// An SVG with `currentColor` becomes a template, and the menu bar gives it a color.
NSImage *load_icon(std::string const &file) {
    if (file.empty()) {
        return nil;
    }
    bool const is_source = file.starts_with("<svg");
    NSString *path = is_source ? nil : image_path(file);
    NSString *source = is_source ? native_string(file) : nil;
    if ([path.pathExtension.lowercaseString isEqualToString:@"svg"]) {
        source = [NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:nil];
    }
    // AppKit paints `currentColor` in black, and a template uses only the alpha.
    NSImage *image = source != nil ? [[NSImage alloc] initWithData:[source dataUsingEncoding:NSUTF8StringEncoding]] : [[NSImage alloc] initWithContentsOfFile:path];
    if (image == nil || image.size.height <= 0) {
        NSLog(@"composi: no image at %@", path);
        return nil;
    }
    [image setTemplate:[source containsString:@"currentColor"]]; // `template` is a word of C++
    image.size = NSMakeSize(image.size.width * kIconHeight / image.size.height, kIconHeight);
    return image;
}

} // namespace

layout::Rect from_top_left(NSRect rect) {
    double const top = NSMaxY(NSScreen.screens.firstObject.frame);
    return {{NSMinX(rect), top - NSMaxY(rect)}, {rect.size.width, rect.size.height}};
}

TrayIconElement::TrayIconElement(std::shared_ptr<TrayAnchor> const &anchor)
    : item_([NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength]),
      target_([[ComposiTrayTarget alloc] init]),
      anchor_(anchor) {
    NSStatusBarButton *button = item_.button;
    target_.element = this;
    button.target = target_;
    button.action = @selector(click:);
    // The button removes its highlight when the user releases the mouse.
    __weak ComposiTrayTarget *target = target_;
    clicks_ = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskLeftMouseDown | NSEventMaskRightMouseDown
                                                    handler:^NSEvent *(NSEvent *event) {
                                                        if (target.element == nullptr || event.window == nil || event.window != button.window) {
                                                            return event;
                                                        }
                                                        bool const control = (event.modifierFlags & NSEventModifierFlagControl) != 0;
                                                        target.element->clicked(event.type == NSEventTypeRightMouseDown || control);
                                                        return nil;
                                                    }];
    auto const on_screen = [=] {
        return [button.window convertRectToScreen:[button convertRect:button.bounds toView:nil]];
    };
    anchor_->frame = [=]() -> std::optional<layout::Rect> {
        return button.window != nil ? std::optional(from_top_left(on_screen())) : std::nullopt;
    };
    anchor_->is_pressed = [=] {
        return button.window != nil && NSEvent.pressedMouseButtons != 0 && NSMouseInRect(NSEvent.mouseLocation, on_screen(), NO);
    };
}

TrayIconElement::~TrayIconElement() {
    [NSEvent removeMonitor:clicks_];
    target_.element = nullptr;
    *anchor_ = {};
    [NSStatusBar.systemStatusBar removeStatusItem:item_];
}

void TrayIconElement::set(SystemTrayOptions const &options,
                          std::function<void(bool)> click,
                          bool is_open) {
    NSStatusBarButton *button = item_.button;
    if (options.icon != file_) {
        file_ = options.icon;
        button.image = load_icon(file_);
    }
    button.title = native_string(options.title);
    button.imagePosition = options.title.empty() ? NSImageOnly : NSImageLeading;
    button.toolTip = options.tooltip.empty() ? nil : native_string(options.tooltip);
    button.accessibilityLabel = button.toolTip;
    click_ = std::move(click);
    show_highlight(is_open);
}

/// This macOS ignores `highlight:`, so a layer has the look of an open menu in the menu bar.
void TrayIconElement::show_highlight(bool on) {
    NSStatusBarButton *button = item_.button;
    if (@available(macOS 27,
                      *)) {
        button.wantsLayer = YES;
        if (highlight_.superlayer != button.layer) {
            [button.layer insertSublayer:highlight_ atIndex:0];
        }
        NSRect const frame = NSInsetRect(
           button.bounds,
           0,
           std::max(0.0, (button.bounds.size.height - kHighlightHeight) / 2));
        highlight_.frame = frame;
        highlight_.cornerRadius = frame.size.height / 2;
        // The layer is in front of the icon, so its color must be the one of the menu bar, only lighter or darker.
        NSAppearanceName const name = [button.effectiveAppearance bestMatchFromAppearancesWithNames:@[ NSAppearanceNameAqua, NSAppearanceNameDarkAqua ]];
        bool const is_dark = [name isEqualToString:NSAppearanceNameDarkAqua];
        highlight_.backgroundColor = [NSColor colorWithWhite:is_dark ? 1 : 0 alpha:0.15].CGColor;
        highlight_.hidden = !on;
    } else {
        [button highlight:on];
    }
}

void TrayIconElement::clicked(bool is_secondary) const {
    std::function<void(bool)> const click = click_; // a copy, because the function can replace the original
    if (click) {
        click(is_secondary);
    }
}

namespace {

struct TrayIconNode : layout::LayoutNode {
    std::shared_ptr<TrayAnchor> anchor;
    SystemTrayOptions options;
    std::function<void(bool)> click;
    bool is_open;
    TrayIconNode(std::shared_ptr<TrayAnchor> a,
                 SystemTrayOptions o,
                 std::function<void(bool)> c,
                 bool on)
        : anchor(std::move(a)),
          options(std::move(o)),
          click(std::move(c)),
          is_open(on) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<TrayIconElement>(anchor);
    }
    void update(layout::Element &element) const override {
        static_cast<TrayIconElement &>(element).set(
           options,
           click,
           is_open);
    }
};

} // namespace

Chain tray_icon(std::shared_ptr<TrayAnchor> anchor,
                SystemTrayOptions options,
                std::function<void(bool)> click,
                bool is_open) {
    return Chain{std::make_shared<TrayIconNode>(
       std::move(anchor),
       std::move(options),
       std::move(click),
       is_open)};
}

} // namespace composi::ui
