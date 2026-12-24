#include "app.hpp"

#include "focus.hpp"
#include "scroll.hpp"
#include "window.hpp"

#include "compose/appkit/run.hpp"
#include "compose/reactive/drain.hpp"

#import <QuartzCore/QuartzCore.h>

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <vector>

namespace compose::appkit {
namespace {

App *g_current = nullptr;

/// The new items of a lazy stack can be smaller than the estimate, and then more items are visible. Two passes are usual.
constexpr int kMaxItemPasses = 10;

/// Ends run() instead of the process, so that each effect gets its cleanup.
void stop_loop() {
    [NSApp stop:nil];
    // The loop reads the stop flag only after an event.
    [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil subtype:0 data1:0 data2:0] atStart:YES];
}

/// Updates the app that is alive when the main queue runs the block.
void schedule_update() {
    if (NSThread.isMainThread && App::current() != nullptr && App::current()->is_requesting_items()) {
        return; // another thread can call this too, and its update must not get lost
    }
    dispatch_async(dispatch_get_main_queue(), ^{
        if (App *app = App::current()) {
            app->update();
        }
    });
}

NSMenu *make_menu() {
    NSMenu *app = [[NSMenu alloc] init];
    [app addItemWithTitle:@"Close Window" action:@selector(performClose:) keyEquivalent:@"w"];
    [app addItemWithTitle:@"Quit" action:@selector(terminate:) keyEquivalent:@"q"];
    NSMenuItem *item = [[NSMenuItem alloc] init];
    item.submenu = app;
    // The keys such as cmd-C and cmd-V work in a text input only through a menu.
    NSMenu *edit = [[NSMenu alloc] initWithTitle:@"Edit"];
    [edit addItemWithTitle:@"Undo" action:@selector(undo:) keyEquivalent:@"z"];
    [edit addItemWithTitle:@"Redo" action:@selector(redo:) keyEquivalent:@"Z"];
    [edit addItem:NSMenuItem.separatorItem];
    [edit addItemWithTitle:@"Cut" action:@selector(cut:) keyEquivalent:@"x"];
    [edit addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
    [edit addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
    [edit addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
    NSMenuItem *edit_item = [[NSMenuItem alloc] init];
    edit_item.submenu = edit;

    NSMenu *menu = [[NSMenu alloc] init];
    [menu addItem:item];
    [menu addItem:edit_item];
    return menu;
}

} // namespace

PlatformHandle App::WindowTree::create(Node const &node, PlatformHandle parent) {
    PlatformHandle const handle = Tree::create(node, parent);
    bool const is_window = dynamic_cast<WindowElement *>(static_cast<layout::Element *>(handle)) != nullptr;
    if (is_window == (parent == nullptr)) {
        return handle;
    }
    destroy(handle);
    throw std::logic_error(is_window ? "compose: a Window cannot be inside another Window" : "compose: the content of run() can declare only a Window at the top");
}

App::App(NodeBuilder content) : composition_(std::move(content), tree_) {
    composition_.mount();
    g_current = this;
    set_recompose_listener(schedule_update);
}

App::~App() {
    set_recompose_listener({});
    g_current = nullptr;
}

App *App::current() { return g_current; }

std::vector<WindowElement *> App::windows() {
    std::vector<WindowElement *> found;
    for (layout::Element *child : tree_.root().children()) {
        found.push_back(static_cast<WindowElement *>(child)); // WindowTree accepts nothing else here
    }
    return found;
}

void App::update_layout() {
    drain();
    for (WindowElement *window : windows()) {
        window->update_layout();
    }
}

bool App::request_items() {
    requesting_items_ = true;
    bool const requested = ScrollElement::request_items();
    requesting_items_ = false;
    return requested;
}

void App::update() {
    if (updating_) {
        return;
    }
    updating_ = true;
    [CATransaction begin];
    CATransaction.disableActions = YES; // without this, each layer fades or moves to its new values in 0.25 seconds
    update_layout();
    for (int pass = 0; pass < kMaxItemPasses && request_items(); ++pass) {
        update_layout();
    }
    auto const all = windows();
    for (WindowElement *window : all) {
        if (NSApp.running) {
            window->show_once(next_place_);
        }
    }
    FocusElement::apply_all();
    FocusElement::report_all();
    ScrollElement::request_items(); // the focus can be in another item now, and then one more update follows
    for (WindowElement *window : all) {
        window->report_hover(); // an element can move to the pointer or away from it
    }
    [CATransaction commit];
    updating_ = false;
    if (NSApp.running && std::ranges::none_of(all, &WindowElement::is_open)) {
        stop_loop();
    }
}

} // namespace compose::appkit

@interface ComposeAppDelegate : NSObject <NSApplicationDelegate>
@end

@implementation ComposeAppDelegate

- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)__unused sender {
    compose::appkit::stop_loop();
    return NSTerminateCancel;
}

@end

int compose::appkit::run(NodeBuilder content) {
    @autoreleasepool {
        NSApplication *app = [NSApplication sharedApplication];
        app.activationPolicy = NSApplicationActivationPolicyRegular;
        app.mainMenu = make_menu();
        ComposeAppDelegate *delegate = [[ComposeAppDelegate alloc] init];
        app.delegate = delegate;
        App const composition(std::move(content));
        schedule_update(); // shows the windows when the loop runs
        [app activateIgnoringOtherApps:YES];
        [app run];
        app.delegate = nil;
    }
    return 0;
}
