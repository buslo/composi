#include "window.hpp"

#include "app.hpp"
#include "focus.hpp"
#include "hover.hpp"
#include "visual.hpp"

#include "compose/composition/component.hpp"
#include "compose/layout/element.hpp"
#include "compose/layout/node.hpp"

#include <cmath>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

/// Reports each change of the focus.
@interface ComposeWindow : NSWindow
@end

@implementation ComposeWindow

- (BOOL)makeFirstResponder:(NSResponder *)responder {
    BOOL const accepted = [super makeFirstResponder:responder];
    // An update that replaces the focused view takes its focus away. The update reports the result at its end.
    compose::appkit::App const *app = compose::appkit::App::current();
    if (app != nullptr && !app->is_updating()) {
        compose::appkit::FocusElement::report_all();
    }
    return accepted;
}

@end

/// The content view and the delegate of one window. It follows the pointer for all elements, because AppKit sends
/// no event to a view that appears, moves, or scrolls below a pointer that does not move.
@interface ComposeWindowView : NSView <NSWindowDelegate>
@property(nonatomic) compose::appkit::WindowElement *element; // null after the element is gone
- (void)reportHover;
@end

@implementation ComposeWindowView {
    std::optional<NSPoint> _pointer; // the place in the window, or nothing outside of it
}

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    NSTrackingAreaOptions const options = NSTrackingMouseEnteredAndExited | NSTrackingMouseMoved | NSTrackingActiveInActiveApp | NSTrackingInVisibleRect;
    [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect options:options owner:self userInfo:nil]];
    // Each scroll view below sends this, and `scrolled:` ignores the other windows.
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(scrolled:) name:NSViewBoundsDidChangeNotification object:nil];
    return self;
}

- (void)movePointer:(std::optional<NSPoint>)pointer {
    _pointer = pointer;
    [self reportHover];
}

- (void)reportHover {
    compose::appkit::HoverElement::report_all(self.window, _pointer);
}

- (void)mouseEntered:(NSEvent *)event {
    [self movePointer:event.locationInWindow];
}

- (void)mouseMoved:(NSEvent *)event {
    [self movePointer:event.locationInWindow];
}

- (void)mouseExited:(NSEvent *)__unused event {
    [self movePointer:std::nullopt];
}

- (void)windowDidResignKey:(NSNotification *)__unused notification {
    [self movePointer:std::nullopt];
}

- (void)scrolled:(NSNotification *)notification {
    compose::appkit::App const *app = compose::appkit::App::current();
    if (static_cast<NSView *>(notification.object).window == self.window && app != nullptr && !app->is_updating()) {
        [self reportHover];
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
}

- (BOOL)windowShouldClose:(NSWindow *)__unused sender {
    return _element == nullptr || _element->request_close();
}

- (void)windowWillClose:(NSNotification *)__unused notification {
    [self updateApp];
}

- (void)updateApp {
    if (_element != nullptr && compose::appkit::App::current() != nullptr) {
        compose::appkit::App::current()->update();
    }
}

@end

namespace compose::appkit {
namespace {

using layout::Element;
using layout::Point;
using layout::Rect;

/// Moves each edge to a whole pixel, so that a text and a thin line stay sharp.
CGRect on_pixels(Point origin, layout::Size size, double scale) {
    auto const snap = [=](double value) { return std::round(value * scale) / scale; };
    double const x = snap(origin.x);
    double const y = snap(origin.y);
    return CGRectMake(x, y, snap(origin.x + size.width) - x, snap(origin.y + size.height) - y);
}

/// Puts the layers and the views of a tree into their parent layer or view.
class Placer {
public:
    explicit Placer(double scale) : scale_(scale) {}

    /// `origin` is the place of `element` in `parent`. `view` is the view of that layer, or nil for a plain layer.
    void place_all(Element const &element, Point origin, CALayer *parent, NSView *view) const {
        NSMutableArray<NSView *> *views = [NSMutableArray array];
        double depth = 0;
        place(element, origin, parent, views, depth);
        // AppKit finds the view for a click by this order, and not by zPosition.
        if (view != nil && ![view.subviews isEqualToArray:views]) {
            view.subviews = views;
        }
    }

private:
    void place(Element const &element, Point origin, CALayer *parent, NSMutableArray<NSView *> *views, double &depth) const {
        for (Element *child : element.children()) {
            Rect const &frame = child->frame();
            Point const at{origin.x + frame.origin.x, origin.y + frame.origin.y};
            auto *visual = dynamic_cast<Visual *>(child);
            if (visual == nullptr) {
                place(*child, at, parent, views, depth);
                continue;
            }
            CGRect const rect = on_pixels(at, frame.size, scale_);
            NSView *view = visual->view();
            CALayer *layer = visual->layer();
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
                place_all(*child, {at.x - rect.origin.x, at.y - rect.origin.y}, content != nil ? content.layer : layer, content);
            }
            visual->placed();
        }
    }

    double scale_;
};

void notify_appearance(Element &element) {
    if (auto *visual = dynamic_cast<Visual *>(&element)) {
        visual->appearance_changed();
    }
    for (Element *child : element.children()) {
        notify_appearance(*child);
    }
}

struct WindowNode : layout::LayoutNode {
    WindowOptions options;
    NodeBuilder content;
    WindowNode(WindowOptions o, NodeBuilder c) : options(std::move(o)), content(std::move(c)) {}
    NodeList build_content() const override { return content_scope(content); }
    std::size_t identity_salt() const override { return content.identity(); }
    std::unique_ptr<Element> make_element() const override { return std::make_unique<WindowElement>(); }
    void update(Element &element) const override { static_cast<WindowElement &>(element).set(options); }
};

} // namespace

Chain Window(WindowOptions options, NodeBuilder content) { return Chain{std::make_shared<WindowNode>(std::move(options), std::move(content))}; }

WindowElement::WindowElement() {
    NSWindowStyleMask const style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
    window_ = [[ComposeWindow alloc] initWithContentRect:NSMakeRect(0, 0, options_.width, options_.height) styleMask:style backing:NSBackingStoreBuffered defer:NO];
    window_.releasedWhenClosed = NO;
    window_.autorecalculatesKeyViewLoop = YES; // Tab follows the place on the screen
    view_ = [[ComposeWindowView alloc] initWithFrame:NSZeroRect];
    view_.wantsLayer = YES;
    window_.contentView = view_;
    window_.delegate = view_;
    view_.element = this;
}

WindowElement::~WindowElement() {
    view_.element = nullptr;
    window_.delegate = nil;
    [window_ close];
}

void WindowElement::set(WindowOptions const &options) {
    if (options.title_bar != options_.title_bar) {
        NSSize const size = view_.bounds.size;
        window_.styleMask = options.title_bar ? window_.styleMask & ~NSWindowStyleMaskFullSizeContentView : window_.styleMask | NSWindowStyleMaskFullSizeContentView;
        window_.titlebarAppearsTransparent = !options.title_bar;
        window_.titleVisibility = options.title_bar ? NSWindowTitleVisible : NSWindowTitleHidden;
        [window_ setContentSize:size]; // the bar is part of the content now, or it is not anymore
    }
    if (options.width != options_.width || options.height != options_.height) {
        [window_ setContentSize:NSMakeSize(options.width, options.height)];
    }
    if (options.title != options_.title) {
        window_.title = @(options.title.c_str());
    }
    options_ = options;
}

void WindowElement::update_layout() {
    NSSize const size = view_.bounds.size;
    reset();
    place({}, layout::Size{size.width, size.height});
    Placer(window_.backingScaleFactor).place_all(*this, {}, view_.layer, view_);
}

void WindowElement::show_once(NSPoint &next) {
    if (std::exchange(shown_, true)) {
        return;
    }
    [window_ center];
    next = [window_ cascadeTopLeftFromPoint:next];
    [window_ makeKeyAndOrderFront:nil];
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

void WindowElement::report_hover() const { [view_ reportHover]; }

void WindowElement::appearance_changed() { notify_appearance(*this); }

layout::Size WindowElement::pick_size(layout::Proposal proposal) { return {proposal.width.value_or(0), proposal.height.value_or(0)}; }

void WindowElement::place_children(layout::Proposal proposal, layout::Size size) {
    for (Element *child : children()) {
        child->place(layout::Alignment{}.place(size, child->measure(proposal)), proposal);
    }
}

} // namespace compose::appkit
