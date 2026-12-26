#include "window.hpp"

#include "accessibility.hpp"
#include "animated.hpp"
#include "app.hpp"
#include "drag_box.hpp"
#include "drag_drop.hpp"
#include "focus.hpp"
#include "hover.hpp"
#include "kept_alive.hpp"
#include "popup.hpp"
#include "presentation.hpp"
#include "scroll.hpp"
#include "text.hpp"
#include "transition.hpp"
#include "tray.hpp"
#include "visual.hpp"

#include "composi/composition/component.hpp"
#include "composi/layout/element.hpp"
#include "composi/layout/lazy_stack.hpp"
#include "composi/layout/node.hpp"
#include "composi/ui/platform/system_tray.hpp"
#include "composi/ui/platform/undo_element.hpp"
#include "composi/ui/platform/window_content.hpp"
#include "composi/ui/widgets.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

/// NSWindow has these for the undo of a text, but no header declares them.
@interface NSWindow (ComposiUndo)
- (void)undo:(id)sender;
- (void)redo:(id)sender;
@end

/// The content view and the delegate of one window.
@interface ComposiWindowView : ComposiPointerView <NSWindowDelegate>
@property(nonatomic) composi::ui::WindowElement *element; // null after the element is gone
@end

/// Reports each change of the focus, handles Undo and Redo, and puts the window buttons into the WindowDragBox.
@interface ComposiWindow : NSWindow
- (void)placeButtons;
@end

/// The window of a SystemTray. It gets the keys without the rest of the app, so the windows of the app stay behind.
@interface ComposiTrayPanel : NSPanel
@end

@implementation ComposiWindow {
    std::vector<NSRect> _standardFrames; // of the three buttons, or empty while they are at their standard place
    double _standardHeight;              // of the title bar
    BOOL _placing;
}

- (std::vector<NSButton *>)buttons {
    return {
        [self standardWindowButton:NSWindowCloseButton],
        [self standardWindowButton:NSWindowMiniaturizeButton],
        [self standardWindowButton:NSWindowZoomButton],
    };
}

/// AppKit has no function for this. The buttons are in the title bar, and the title bar is in a container at the top edge.
/// The container cuts its content, so it must reach down to the buttons. It lets the clicks on its empty part through.
- (void)placeButtons {
    BOOL const native = (self.styleMask & NSWindowStyleMaskFullSizeContentView) == 0 || (self.styleMask & NSWindowStyleMaskFullScreen) != 0;
    composi::ui::DragBoxElement const *box = native ? nullptr : composi::ui::DragBoxElement::with_buttons(self);
    if (_placing || (box == nullptr && _standardFrames.empty())) {
        return;
    }
    std::vector<NSButton *> const buttons = [self buttons];
    NSView *container = buttons[0].superview.superview;
    // AppKit puts them back one by one at each resize and at each new title.
    std::vector<NSView *> observed(buttons.begin(), buttons.end());
    observed.push_back(container);
    if (_standardFrames.empty()) {
        for (NSButton *button : buttons) {
            _standardFrames.push_back(button.frame);
        }
        _standardHeight = container.frame.size.height;
        for (NSView *view : observed) {
            view.postsFrameChangedNotifications = YES;
            [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(buttonsMoved:) name:NSViewFrameDidChangeNotification object:view];
        }
    }
    _placing = YES;
    double const top = self.frame.size.height;
    NSRect const first = _standardFrames.front();
    if (box == nullptr) {
        if ((self.styleMask & NSWindowStyleMaskFullScreen) == 0) {
            container.frame = NSMakeRect(
               0,
               top - _standardHeight,
               self.frame.size.width,
               _standardHeight);
            for (std::size_t i = 0; i < buttons.size(); ++i) {
                buttons[i].frame = _standardFrames[i];
            }
        }
        for (NSView *view : observed) {
            [NSNotificationCenter.defaultCenter removeObserver:self name:NSViewFrameDidChangeNotification object:view];
        }
        _standardFrames.clear();
    } else {
        using composi::layout::Align;
        // At an edge of the box, the buttons keep the distance that they have in a title bar.
        double const space_x = first.origin.x;
        double const space_y = (_standardHeight - first.size.height) / 2;
        auto const inset = [](Align align, double space) {
            return align == Align::Start ? space : align == Align::End ? -space
                                                                       : 0;
        };
        NSRect const area = [box->view() convertRect:box->view().bounds toView:nil];
        composi::layout::Size const group{
            NSMaxX(_standardFrames.back()) - first.origin.x,
            first.size.height,
        };
        composi::layout::Point const at = box->window_buttons->place(
           {area.size.width, area.size.height},
           group);
        double const x = std::round(area.origin.x + at.x + inset(box->window_buttons->x, space_x));
        double const y = std::round(NSMaxY(area) - at.y - inset(box->window_buttons->y, space_y) - group.height); // from the bottom of the window

        double const height = std::max(_standardHeight, top - y + space_y);
        container.frame = NSMakeRect(
           0,
           top - height,
           self.frame.size.width,
           height);
        for (std::size_t i = 0; i < buttons.size(); ++i) {
            NSRect const target = NSMakeRect(
               x + _standardFrames[i].origin.x - first.origin.x,
               y,
               first.size.width,
               first.size.height);
            buttons[i].frame = [buttons[i].superview convertRect:target fromView:nil];
        }
    }
    [buttons[0].superview updateTrackingAreas]; // for the symbols that appear below the pointer
    _placing = NO;
}

// AppKit also moves the buttons in its layout pass, after the last frame change that buttonsMoved: sees.
- (void)layoutIfNeeded {
    [super layoutIfNeeded];
    [self placeButtons];
}

- (void)buttonsMoved:(NSNotification *)__unused notification {
    [self placeButtons];
}

/// Finds the next stop of Tab. An overlay keeps the focus inside it.
- (void)selectFrom:(NSView *)view step:(NSView * (^)(NSView *) )step {
    NSView *next = view;
    for (int i = 0; i < 1000 && next != nil; ++i) {
        next = step(next);
        if (next == view) {
            return;
        }
        if (next != nil && !composi::ui::OverlayElement::covers(next)) {
            [self makeFirstResponder:next];
            return;
        }
    }
}

- (void)selectKeyViewFollowingView:(NSView *)view {
    if (composi::ui::OverlayElement::front(self) == nullptr) {
        [super selectKeyViewFollowingView:view];
        return;
    }
    [self selectFrom:view
                step:^(NSView *from) {
                    return from.nextValidKeyView;
                }];
}

- (void)selectKeyViewPrecedingView:(NSView *)view {
    if (composi::ui::OverlayElement::front(self) == nullptr) {
        [super selectKeyViewPrecedingView:view];
        return;
    }
    [self selectFrom:view
                step:^(NSView *from) {
                    return from.previousValidKeyView;
                }];
}

- (void)selectNextKeyView:(id)sender {
    NSResponder *focused = composi::ui::FocusElement::focused_view(self);
    if (composi::ui::OverlayElement::front(self) == nullptr || ![focused isKindOfClass:NSView.class]) {
        [super selectNextKeyView:sender];
        return;
    }
    [self selectKeyViewFollowingView:static_cast<NSView *>(focused)];
}

- (void)selectPreviousKeyView:(id)sender {
    NSResponder *focused = composi::ui::FocusElement::focused_view(self);
    if (composi::ui::OverlayElement::front(self) == nullptr || ![focused isKindOfClass:NSView.class]) {
        [super selectPreviousKeyView:sender];
        return;
    }
    [self selectKeyViewPrecedingView:static_cast<NSView *>(focused)];
}

- (BOOL)makeFirstResponder:(NSResponder *)responder {
    if (!composi::ui::OverlayElement::accepts_focus(responder)) {
        return NO;
    }
    BOOL const accepted = [super makeFirstResponder:responder];
    composi::ui::App::focus_moved();
    return accepted;
}

/// A popup in front keeps the keys, also after a click on this window.
- (BOOL)canBecomeKeyWindow {
    NSWindow *front = composi::ui::OverlayElement::key_window(self);
    return (front == self || !front.visible) && [super canBecomeKeyWindow];
}

/// The history that Undo and Redo change, or null if a text input has the focus, because it has its own undo.
- (composi::ui::UndoHistory const *)undoHistory {
    NSResponder *focused = self.firstResponder;
    if ([focused isKindOfClass:NSTextView.class] && static_cast<NSTextView *>(focused).editable) {
        return nullptr;
    }
    if (composi::ui::OverlayElement const *overlay = composi::ui::OverlayElement::front(self)) {
        return composi::ui::UndoElement::find(*overlay);
    }
    composi::ui::WindowElement const *element = static_cast<ComposiWindowView *>(self.contentView).element;
    return element != nullptr ? composi::ui::UndoElement::find(*element) : nullptr;
}

- (void)undo:(id)sender {
    if (composi::ui::UndoHistory const *history = [self undoHistory]) {
        composi::ui::UndoHistory const copy = *history; // an update can remove its element
        copy.undo();
    } else {
        [super undo:sender];
    }
}

- (void)redo:(id)sender {
    if (composi::ui::UndoHistory const *history = [self undoHistory]) {
        composi::ui::UndoHistory const copy = *history;
        copy.redo();
    } else {
        [super redo:sender];
    }
}

- (BOOL)validateMenuItem:(NSMenuItem *)item {
    bool const is_undo = item.action == @selector(undo:);
    if (!is_undo && item.action != @selector(redo:)) {
        return [super validateMenuItem:item];
    }
    std::string const title = is_undo ? "Undo" : "Redo";
    item.title = composi::ui::native_string(title);
    composi::ui::UndoHistory const *history = [self undoHistory];
    if (history == nullptr) {
        return [super validateMenuItem:item]; // AppKit writes "Undo Typing"
    }
    std::string const name = is_undo ? history->undo_name() : history->redo_name();
    if (!name.empty()) {
        item.title = composi::ui::native_string(title + " " + name);
    }
    return is_undo ? history->can_undo() : history->can_redo();
}

/// An overlay covers only the content. A click on the title bar or on a window button must also close a menu.
- (void)sendEvent:(NSEvent *)event {
    if (event.type == NSEventTypeLeftMouseDown || event.type == NSEventTypeRightMouseDown) {
        NSView *hit = [self.contentView.superview hitTest:event.locationInWindow];
        if (![hit isDescendantOf:self.contentView]) {
            composi::ui::OverlayElement::close_menus(self);
        }
    }
    [super sendEvent:event];
}

@end

@implementation ComposiTrayPanel

- (BOOL)canBecomeKeyWindow {
    NSWindow *front = composi::ui::OverlayElement::key_window(self);
    return front == self || !front.visible;
}

- (BOOL)canBecomeMainWindow {
    return NO;
}

- (BOOL)makeFirstResponder:(NSResponder *)responder {
    if (!composi::ui::OverlayElement::accepts_focus(responder)) {
        return NO;
    }
    BOOL const accepted = [super makeFirstResponder:responder];
    composi::ui::App::focus_moved();
    return accepted;
}

/// Cmd-W. AppKit only beeps for a window without a close button.
- (void)performClose:(id)__unused sender {
    [self.delegate windowShouldClose:self];
}

@end

@implementation ComposiWindowView {
    ComposiDropTextView *_editor; // of the text field with the focus
}

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    [self followPointer:NSTrackingActiveInActiveApp];
    // Each scroll view below sends this, and `scrolled:` ignores the other windows.
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(scrolled:) name:NSViewBoundsDidChangeNotification object:nil];
    return self;
}

/// With a WindowDragBox, only the box moves the window.
- (BOOL)mouseDownCanMoveWindow {
    return !composi::ui::DragBoxElement::is_in(self.window);
}

- (void)windowDidExitFullScreen:(NSNotification *)__unused notification {
    [self updateApp];
}

- (void)windowDidResignKey:(NSNotification *)__unused notification {
    if (composi::ui::OverlayElement::key_window(self.window) == self.window) { // or a popup has the keys now
        self.pointer = std::nullopt;
    }
    if (_element == nullptr || !_element->is_panel()) {
        return;
    }
    __weak ComposiWindowView *view = self;
    bool const on_icon = _element->icon_is_pressed(); // the user can release the button before the block runs
    dispatch_async(dispatch_get_main_queue(), ^{      // the next key window is not known yet
        if (!on_icon && view.element != nullptr && !composi::ui::has_keys(view.window)) {
            view.element->request_close();
        }
    });
}

/// A click that brings this window to the front gives the keys to its popup.
- (void)windowDidBecomeMain:(NSNotification *)__unused notification {
    [self giveKeysToPopup];
}

- (void)windowDidEndSheet:(NSNotification *)__unused notification {
    [self giveKeysToPopup];
}

- (void)giveKeysToPopup {
    NSWindow *front = composi::ui::OverlayElement::key_window(self.window);
    if (front != self.window && front.visible) {
        [front makeKeyWindow];
    }
}

- (void)windowDidMove:(NSNotification *)__unused notification {
    composi::ui::OverlayElement::close_menus(self.window);
    [self placeOverlays];
    if (_element != nullptr) {
        _element->keep_place();
    }
}

/// AppKit changes the size of the content before the place of the window is final.
- (void)windowDidResize:(NSNotification *)__unused notification {
    [self placeOverlays];
    if (_element != nullptr) {
        _element->keep_place();
    }
}

/// The place of a panel depends on the place of the window on the screen.
- (void)placeOverlays {
    if (composi::ui::OverlayElement::front(self.window) != nullptr) {
        [self updateApp];
    }
}

- (void)scrolled:(NSNotification *)notification {
    composi::ui::App const *app = composi::ui::App::current();
    if (_element != nullptr && composi::ui::owner_of(static_cast<NSView *>(notification.object).window) == self.window && app != nullptr && !app->is_updating()) {
        composi::ui::ScrollElement::request_items(); // this writes a State, so an update follows
        _element->report_hover();
    }
}

- (BOOL)isFlipped {
    return YES;
}

- (void)setFrameSize:(NSSize)size {
    [super setFrameSize:size];
    [self updateApp];
}

- (void)viewDidChangeBackingProperties {
    [super viewDidChangeBackingProperties];
    [self updateApp];
}

- (void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    if (_element != nullptr) {
        _element->appearance_changed();
    }
    if (composi::ui::App const *app = composi::ui::App::current()) {
        app->refresh_system(); // this writes a State, so an update follows
    }
}

- (BOOL)windowShouldClose:(NSWindow *)__unused sender {
    return _element == nullptr || _element->request_close();
}

- (id)windowWillReturnFieldEditor:(NSWindow *)__unused sender toObject:(id)client {
    return [ComposiDropTextView editorFor:client in:&_editor];
}

- (void)windowWillClose:(NSNotification *)__unused notification {
    [self updateApp];
}

/// The front overlay blocks everything behind it, for VoiceOver too. A popup lists its own content.
- (NSArray *)accessibilityChildren {
    if (_element == nullptr) {
        return @[];
    }
    composi::ui::OverlayElement const *overlay = composi::ui::OverlayElement::front(self.window);
    return overlay != nullptr ? (overlay->has_popup() ? @[] : @[ overlay->view() ]) : composi::ui::accessibility_children(*_element, self);
}

- (id)accessibilityHitTest:(NSPoint)point {
    return composi::ui::accessibility_hit(self, point);
}

- (void)updateApp {
    if (_element != nullptr && composi::ui::App::current() != nullptr) {
        composi::ui::App::current()->update();
    }
}

@end

namespace composi::ui {
namespace {

using layout::Element;
using layout::Point;
using layout::Rect;

/// Moves each edge to a whole pixel, so that a text and a thin line stay sharp.
CGRect on_pixels(Point origin,
                 layout::Size size,
                 double scale) {
    auto const snap = [=](double value) {
        return std::round(value * scale) / scale;
    };
    double const x = snap(origin.x);
    double const y = snap(origin.y);
    return CGRectMake(
       x,
       y,
       snap(origin.x + size.width) - x,
       snap(origin.y + size.height) - y);
}

void notify_appearance(Element &element) {
    if (auto *visual = dynamic_cast<Visual *>(&element)) {
        visual->appearance_changed();
    }
    for (Element *child : element.children()) {
        notify_appearance(*child);
    }
}

/// Puts the layers and the views of a tree into their parent layer or view.
class Placer {
public:
    explicit Placer(double scale)
        : scale_(scale) {}

    /// `origin` is the place of `element` in `parent`. `view` is the view of that layer, or nil for a plain layer.
    /// `front` goes in front of the children. Only the root has it.
    void place_all(Element const &element,
                   Point origin,
                   CALayer *parent,
                   NSView *view,
                   std::vector<OverlayElement *> const &front = {},
                   std::optional<AnimationOptions> const &animation = {}) const {
        NSMutableArray<NSView *> *views = [NSMutableArray array];
        double depth = 0;
        place(
           element,
           origin,
           parent,
           views,
           depth,
           animation);
        for (OverlayElement const *overlay : front) {
            [views addObject:overlay->cover()];
            overlay->cover().frame = view.bounds;
            overlay->cover().layer.zPosition = depth++;
        }
        NSArray<NSView *> *old = view.subviews;
        for (NSUInteger i = 0; i < old.count; ++i) {
            if (is_leaving(old[i])) {
                [views insertObject:old[i] atIndex:std::min(i, views.count)];
            }
        }
        // AppKit finds the view for a click by this order, and not by zPosition.
        if (view != nil && ![view.subviews isEqualToArray:views]) {
            view.subviews = views;
        }
    }

    /// Starts the way in of each new element. All views must be in the window.
    void animate_in() const {
        for (TransitioningElement *element : inserted_) {
            element->animate_in_once();
        }
    }

    /// Gives the current appearance, the way in, and the focus to the elements that were hidden. All views must be in the window.
    void refresh_returned() const {
        for (KeptAliveView *element : returned_) {
            notify_appearance(*element);
            element->come_back();
        }
    }

private:
    void place(Element const &element,
               Point origin,
               CALayer *parent,
               NSMutableArray<NSView *> *views,
               double &depth,
               std::optional<AnimationOptions> const &animation) const {
        for (Element *child : element.children()) {
            if (dynamic_cast<OverlayElement const *>(child) != nullptr) {
                continue; // the window places it in front of everything
            }
            auto *kept = dynamic_cast<KeptAliveView *>(child);
            bool const changed = kept != nullptr && kept->take_change();
            if (child->is_hidden()) {
                if (changed) {
                    kept->hide();
                }
                continue; // its view leaves the window, at once or after its way out, and thus gets no event and no focus
            }
            if (changed) {
                kept->show();
            }
            Rect const &frame = child->frame();
            Point const at{origin.x + frame.origin.x, origin.y + frame.origin.y};
            auto *visual = dynamic_cast<Visual *>(child);
            if (visual == nullptr) {
                if (auto const *stack = dynamic_cast<layout::LazyStackElement const *>(child); stack != nullptr && !stack->is_connected()) {
                    throw std::logic_error("composi: a LazyColumn needs a vertical Scroll around it, and a LazyRow needs a horizontal one");
                }
                auto *animated = dynamic_cast<AnimatedElement *>(child);
                std::optional<AnimationOptions> const own = animated != nullptr ? animated->take() : std::nullopt;
                place(
                   *child,
                   at,
                   parent,
                   views,
                   depth,
                   own ? own : animation);
                continue;
            }
            CGRect const rect = on_pixels(
               at,
               frame.size,
               scale_);
            NSView *view = visual->view();
            CALayer *layer = visual->layer();
            std::optional<OldLook> const old = animation ? std::optional<OldLook>(*visual) : std::nullopt;
            if (view != nil) {
                [views addObject:view];
                view.frame = rect;
            } else {
                if (layer.superlayer != parent) {
                    [parent addSublayer:layer];
                }
                layer.contentsScale = scale_;
                layer.frame = rect;
            }
            layer.zPosition = depth++; // the paint order, for layers and views together
            if (!child->children().empty()) {
                NSView *content = visual->content_view();
                place_all(
                   *child,
                   {at.x - rect.origin.x, at.y - rect.origin.y},
                   content != nil ? content.layer : layer,
                   content,
                   {},
                   animation);
            }
            visual->placed();
            if (changed) {
                returned_.push_back(kept);
            }
            if (auto *transitioning = view != nil ? dynamic_cast<TransitioningElement *>(child) : nullptr; transitioning != nullptr && transitioning->is_inserted) {
                inserted_.push_back(transitioning);
            }
            if (old) {
                old->animate(*visual, *animation);
            }
        }
    }

    double scale_;
    mutable std::vector<TransitioningElement *> inserted_;
    mutable std::vector<KeptAliveView *> returned_;
};

// The standard buttons at the start of a title bar, with the space around them.
constexpr double kButtonsWidth = 78;
constexpr double kButtonsHeight = 28;

struct WindowNode : layout::LayoutNode {
    WindowOptions options;
    NodeBuilder content;
    WindowNode(WindowOptions o,
               NodeBuilder c)
        : options(std::move(o)),
          content(std::move(c)) {}
    NodeList build_content() const override {
        return window_content(
           content,
           options,
           {
               .visible = !options.title_bar,
               .edge = layout::Align::Start,
               .width = kButtonsWidth,
               .height = kButtonsHeight,
           });
    }
    std::size_t identity_salt() const override {
        return content.identity();
    }
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<WindowElement>();
    }
    void update(Element &element) const override {
        static_cast<WindowElement &>(element).set(options);
    }
};

/// The look of the panel of a SystemTray. The native window has the shadow.
NodeBuilder panel_look(TrayPanelKind kind,
                       NodeBuilder const &content) {
    bool const is_menu = kind == TrayPanelKind::Menu;
    RoundedRectangle const shape{is_menu ? 8.0 : 12.0};
    return [=] {
        Box(content)
           | Clip{shape}
           | Background{[=] {
                 Fill(
                    shape,
                    Material{
                        is_menu ? MaterialKind::Menu : MaterialKind::Popover,
                        Blend::BehindWindow,
                    });
             }};
    };
}

struct PanelNode : WindowNode {
    TrayPanelKind kind;
    std::shared_ptr<TrayAnchor const> icon;
    PanelNode(TrayPanelKind k,
              std::shared_ptr<TrayAnchor const> i,
              WindowOptions o,
              NodeBuilder c)
        : WindowNode(std::move(o), std::move(c)),
          kind(k),
          icon(std::move(i)) {}
    NodeList build_content() const override {
        return window_content(
           panel_look(kind, content),
           options,
           {});
    }
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<WindowElement>(icon, kind);
    }
};

} // namespace

Chain Window(WindowOptions options,
             NodeBuilder content) {
    return Chain{std::make_shared<WindowNode>(std::move(options), std::move(content))};
}

Chain tray_panel(TrayPanelKind kind,
                 std::shared_ptr<TrayAnchor const> anchor,
                 std::function<void()> close,
                 NodeBuilder content) {
    return Chain{std::make_shared<PanelNode>(
       kind,
       std::move(anchor),
       WindowOptions{.on_close = std::move(close)},
       std::move(content))};
}

WindowElement::WindowElement(std::shared_ptr<TrayAnchor const> icon,
                             TrayPanelKind kind)
    : icon_(std::move(icon)),
      kind_(kind) {
    if (is_panel()) {
        window_ = [[ComposiTrayPanel alloc] initWithContentRect:NSMakeRect(
                                                                   0,
                                                                   0,
                                                                   1,
                                                                   1)
                                                      styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                                                        backing:NSBackingStoreBuffered
                                                          defer:NO];
        window_.level = NSStatusWindowLevel;
        window_.collectionBehavior = NSWindowCollectionBehaviorMoveToActiveSpace | NSWindowCollectionBehaviorFullScreenAuxiliary;
        window_.hidesOnDeactivate = NO;
        window_.movable = NO;
        window_.opaque = NO;
        window_.backgroundColor = NSColor.clearColor;
        window_.hasShadow = YES;
        make_view();
        [view_ followPointer:NSTrackingActiveAlways]; // it can be open in an app that is not active
        return;
    }
    NSWindowStyleMask const style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
    window_ = [[ComposiWindow alloc] initWithContentRect:NSMakeRect(
                                                            0,
                                                            0,
                                                            options_.width,
                                                            options_.height)
                                               styleMask:style
                                                 backing:NSBackingStoreBuffered
                                                   defer:NO];
    make_view();
}

void WindowElement::make_view() {
    window_.releasedWhenClosed = NO;
    window_.autorecalculatesKeyViewLoop = YES; // Tab follows the place on the screen
    view_ = [[ComposiWindowView alloc] initWithFrame:NSZeroRect];
    view_.wantsLayer = YES;
    window_.contentView = view_;
    window_.delegate = view_;
    view_.element = this;
}

WindowElement::~WindowElement() {
    if (outside_clicks_ != nil) {
        [NSEvent removeMonitor:outside_clicks_];
    }
    view_.element = nullptr;
    window_.delegate = nil;
    [window_ close];
}

void WindowElement::set(WindowOptions const &options) {
    if (is_panel()) {
        options_ = options; // the content decides everything else
        return;
    }
    if (options.title_bar != options_.title_bar) {
        NSSize const size = view_.bounds.size;
        window_.styleMask = options.title_bar ? window_.styleMask & ~NSWindowStyleMaskFullSizeContentView : window_.styleMask | NSWindowStyleMaskFullSizeContentView;
        window_.titlebarAppearsTransparent = !options.title_bar;
        window_.titleVisibility = options.title_bar ? NSWindowTitleVisible : NSWindowTitleHidden;
        [window_ setContentSize:size]; // the bar is part of the content now, or it is not anymore
    }
    NSSize const min = NSMakeSize(options.min_width.value_or(0), options.min_height.value_or(0));
    NSSize const max = NSMakeSize(
       std::max(min.width, options.max_width.value_or(CGFLOAT_MAX)),
       std::max(min.height, options.max_height.value_or(CGFLOAT_MAX)));
    bool const new_size = options.width != options_.width || options.height != options_.height;
    bool const new_limits = !NSEqualSizes(min, window_.contentMinSize) || !NSEqualSizes(max, window_.contentMaxSize);
    if (new_limits) {
        window_.contentMinSize = min;
        window_.contentMaxSize = max;
    }
    if (new_size || new_limits) {
        // AppKit applies the limits only when the user changes the size.
        NSSize const size = new_size ? NSMakeSize(options.width, options.height) : view_.bounds.size;
        [window_ setContentSize:NSMakeSize(
                                   std::clamp(
                                      size.width,
                                      min.width,
                                      max.width),
                                   std::clamp(
                                      size.height,
                                      min.height,
                                      max.height))];
    }
    if (options.title != options_.title) {
        window_.title = @(options.title.c_str());
    }
    options_ = options;
}

bool WindowElement::icon_is_pressed() const {
    return icon_ != nullptr && icon_->is_pressed && icon_->is_pressed();
}

/// Gives the panel the size of its content, and puts it below the icon.
void WindowElement::fit_panel() {
    std::optional<Rect> const found = icon_->frame ? icon_->frame() : std::nullopt;
    Rect const main = from_top_left(NSScreen.screens.firstObject.visibleFrame);
    Rect const icon = found.value_or(Rect{{main.origin.x + main.size.width, main.origin.y}, {}});
    Rect space = main;
    for (NSScreen *screen in NSScreen.screens) {
        Rect const all = from_top_left(screen.frame);
        double const x = icon.origin.x + icon.size.width / 2;
        double const y = icon.origin.y + icon.size.height / 2;
        if (x >= all.origin.x && x < all.origin.x + all.size.width && y >= all.origin.y && y < all.origin.y + all.size.height) {
            space = from_top_left(screen.visibleFrame);
        }
    }
    reset();
    layout::Size const size = tray_panel_size(*this, space.size);
    Point const at = tray_panel_place(
       kind_,
       icon,
       size,
       space);
    double const top = NSMaxY(NSScreen.screens.firstObject.frame);
    NSRect const frame = NSMakeRect(
       at.x,
       top - at.y - size.height,
       size.width,
       size.height);
    if (NSEqualRects(window_.frame, frame)) {
        return;
    }
    [window_ setFrame:frame display:NO];
    __weak NSWindow *window = window_;
    dispatch_async(dispatch_get_main_queue(), ^{ // AppKit takes the shadow from the pixels, so they must be there first
        [window invalidateShadow];
    });
}

void WindowElement::clicked_outside() {
    if (!icon_is_pressed()) {
        request_close();
    }
}

void WindowElement::update_layout() {
    if (is_panel()) {
        fit_panel();
    }
    NSSize const size = view_.bounds.size;
    reset();
    place({}, layout::Size{size.width, size.height});
    auto const overlays = OverlayElement::find_all(*this);
    OverlayElement::hide_others(window_, overlays);
    Placer const placer(window_.backingScaleFactor);
    placer.place_all(
       *this,
       {},
       view_.layer,
       view_,
       overlays);
    placer.refresh_returned();
    // One after the other, because the anchor of a popover can be in the overlay before it.
    for (OverlayElement *overlay : overlays) {
        overlay->update_layout(window_);
        Placer const inside(overlay->view().window.backingScaleFactor); // a popup can be on another screen
        inside.place_all(
           *overlay,
           overlay->origin(),
           overlay->view().layer,
           overlay->view());
        inside.refresh_returned();
        show_popups();
        overlay->animate_in_once();
        inside.animate_in();
    }
    placer.animate_in();
    if (!is_panel()) {
        [static_cast<ComposiWindow *>(window_) placeButtons];
    }
}

void WindowElement::show_popups() const {
    OverlayElement::show_popups(window_);
}

bool WindowElement::show_once(NSPoint &next) {
    if (std::exchange(shown_, true)) {
        return false;
    }
    if (is_panel()) {
        // The panel gets no event for a click in another app, if that app has the keys already.
        outside_clicks_ = [NSEvent addGlobalMonitorForEventsMatchingMask:NSEventMaskLeftMouseDown | NSEventMaskRightMouseDown
                                                                 handler:^(NSEvent *) {
                                                                     clicked_outside();
                                                                 }];
        [window_ makeFirstResponder:FocusElement::first_key_view(*this)]; // the arrow keys of a menu need it
        [window_ makeKeyAndOrderFront:nil];
        show_popups();
        return true;
    }
    std::string const place = options_.place.read ? options_.place.read() : "";
    if (place.empty()) {
        [window_ center];
        next = [window_ cascadeTopLeftFromPoint:next];
    } else {
        [window_ setFrameFromString:native_string(place)]; // it also moves the window if its screen is gone
    }
    [window_ makeKeyAndOrderFront:nil];
    is_placed_ = true;
    show_popups();
    return true;
}

void WindowElement::keep_place() const {
    bool const is_full_screen = (window_.styleMask & NSWindowStyleMaskFullScreen) != 0;
    if (!is_placed_ || !options_.place.write || is_full_screen || window_.miniaturized) {
        return;
    }
    if (std::string const place = window_.stringWithSavedFrame.UTF8String; place != options_.place.read()) {
        options_.place.write(place);
    }
}

bool WindowElement::request_close() {
    if (options_.on_close) {
        std::function<void()> const on_close = options_.on_close; // a copy, because the function can replace the original
        on_close();
        return false;
    }
    open_ = false;
    return true;
}

NSWindow *WindowElement::window() const {
    return window_;
}

void WindowElement::report_hover() const {
    [view_ reportHover];
    OverlayElement::report_hover(window_);
}

void WindowElement::appearance_changed() {
    notify_appearance(*this);
}

layout::Size WindowElement::pick_size(layout::Proposal proposal) {
    return {proposal.width.value_or(0), proposal.height.value_or(0)};
}

void WindowElement::place_children(layout::Proposal proposal,
                                   layout::Size size) {
    for (Element *child : children()) {
        child->place(layout::Alignment{}.place(size, child->measure(proposal)), proposal);
    }
}

} // namespace composi::ui
