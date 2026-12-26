#include "app.hpp"

#include "focus.hpp"
#include "global_shortcut.hpp"
#include "input.hpp"
#include "menu.hpp"
#include "notification.hpp"
#include "popup.hpp"
#include "presentation.hpp"
#include "scroll.hpp"
#include "transition.hpp"
#include "tray.hpp"
#include "window.hpp"

#include "composi/layout/lazy_stack.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/ui/platform/open.hpp"
#include "composi/ui/platform/platform.hpp"
#include "composi/ui/run.hpp"

#import <QuartzCore/QuartzCore.h>

#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <utility>
#include <vector>

namespace composi::ui {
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

/// An input method uses Escape for its marked text.
bool is_escape(NSEvent *event) {
    NSResponder *focused = event.window.firstResponder;
    bool const marked = [focused isKindOfClass:NSTextView.class] && static_cast<NSTextView *>(focused).hasMarkedText;
    return !marked && key_press(event) == KeyPress{.key = kEscapeKey};
}

NSMenu *make_main_menu() {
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

PlatformHandle App::WindowTree::create(Node const &node,
                                       PlatformHandle parent) {
    PlatformHandle const handle = Tree::create(node, parent);
    auto *element = static_cast<layout::Element *>(handle);
    bool const is_window = dynamic_cast<WindowElement *>(element) != nullptr;
    bool const at_top = is_window || dynamic_cast<MenuBarElement *>(element) != nullptr || dynamic_cast<TrayIconElement *>(element) != nullptr || dynamic_cast<GlobalShortcutElement *>(element) != nullptr;
    if (at_top == (parent == nullptr)) {
        new_.insert(handle);
        if (auto *transitioning = dynamic_cast<TransitioningElement *>(element)) {
            transitioning->can_leave = dynamic_cast<layout::LazyStackElement *>(static_cast<layout::Element *>(parent)) == nullptr;
            transitioning->is_inserted = transitioning->can_leave && !new_.contains(parent);
        }
        return handle;
    }
    destroy(handle);
    throw std::logic_error(is_window ? "composi: a Window cannot be inside another Window" : at_top ? "composi: a MenuBar, a SystemTray, and a GlobalShortcut cannot be inside a Window"
                                                                                                    : "composi: the content of run() can declare only a Window, a MenuBar, a SystemTray, or a GlobalShortcut at the top");
}

void App::WindowTree::will_remove(PlatformHandle handle) {
    if (begin_exit(*static_cast<layout::Element *>(handle))) {
        leaving_ = handle;
    }
}

void App::WindowTree::destroy(PlatformHandle handle) {
    new_.erase(handle); // another element can get the same address
    Tree::destroy(handle);
    if (handle == leaving_) {
        leaving_ = nullptr;
        finish_exit();
    }
}

App::App(NodeBuilder content)
    : composition_(system_.around(std::move(content)), tree_) {
    composition_.mount();
    g_current = this;
    set_recompose_listener(schedule_update);
}

App::~App() {
    set_recompose_listener({});
    g_current = nullptr;
}

App *App::current() {
    return g_current;
}

void App::focus_moved() {
    if (g_current != nullptr && !g_current->updating_) {
        FocusElement::report_all();
        ScrollElement::request_items(); // a lazy stack keeps the item with the focus
    }
}

std::vector<WindowElement *> App::windows() {
    std::vector<WindowElement *> found;
    for (layout::Element *child : tree_.root().children()) {
        if (auto *window = dynamic_cast<WindowElement *>(child)) {
            found.push_back(window);
        }
    }
    return found;
}

std::vector<TrayIconElement *> App::tray_icons() {
    std::vector<TrayIconElement *> found;
    for (layout::Element *child : tree_.root().children()) {
        if (auto *icon = dynamic_cast<TrayIconElement *>(child)) {
            found.push_back(icon);
        }
    }
    return found;
}

bool App::has_open_window() {
    return std::ranges::any_of(windows(), [](WindowElement const *window) {
        return !window->is_panel() && window->is_open();
    });
}

bool App::escape_panel(NSWindow *window) {
    for (WindowElement *element : windows()) {
        if (element->is_panel() && element->window() == owner_of(window)) {
            element->request_close();
            return true;
        }
    }
    return false;
}

void App::update_dock() {
    NSApplicationActivationPolicy const policy = has_tray() && !has_open_window() ? NSApplicationActivationPolicyAccessory : NSApplicationActivationPolicyRegular;
    if (NSApp.activationPolicy != policy) {
        NSApp.activationPolicy = policy;
    }
}

void App::update_layout() {
    drain();
    tree_.clear_new();
    for (WindowElement *window : windows()) {
        window->update_layout();
    }
}

bool App::request_items() {
    requesting_items_ = true;
    bool const written = run_after_layout();
    bool const requested = ScrollElement::request_items() || written;
    requesting_items_ = false;
    return requested;
}

void App::launch() {
    launched_ = true;
    schedule_update();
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
    if (launched_) {
        update_dock(); // before a new window, because only an app in the Dock has a menu bar
    }
    for (WindowElement *window : all) {
        if (launched_) {
            bool const is_new = window->show_once(next_place_);
            if (is_new && !window->is_panel() && has_tray()) {
                [NSApp activateIgnoringOtherApps:YES]; // the panel and the menu of the icon do not make the app active
            }
        }
    }
    OverlayElement::move_focus(); // before the State of a Focused, because that one wins
    FocusElement::apply_all();
    FocusElement::report_all();
    ScrollElement::request_items(); // the focus can be in another item now, and then one more update follows
    for (WindowElement *window : all) {
        window->report_hover(); // an element can move to the pointer or away from it
    }
    [CATransaction commit];
    updating_ = false;
    if (NSApp.running && !has_tray() && !has_open_window()) {
        stop_loop();
    }
}

} // namespace composi::ui

@interface ComposiAppDelegate : NSObject <NSApplicationDelegate>
@end

@implementation ComposiAppDelegate

/// A file that starts the app can cause an update before this, and that one shows no window.
- (void)applicationDidFinishLaunching:(NSNotification *)__unused notification {
    composi::ui::App::current()->launch();
}

- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)__unused sender {
    composi::ui::stop_loop();
    return NSTerminateCancel;
}

- (void)application:(NSApplication *)__unused app openURLs:(NSArray<NSURL *> *)urls {
    std::vector<std::filesystem::path> files;
    for (NSURL *url in urls) {
        if (url.fileURL) {
            files.emplace_back(url.fileSystemRepresentation);
        } else {
            composi::ui::open_link(url.absoluteString.UTF8String);
        }
    }
    composi::ui::open_files(std::move(files));
}

/// Without an OnReopen, AppKit shows a minimized window itself.
- (BOOL)applicationShouldHandleReopen:(NSApplication *)__unused app hasVisibleWindows:(BOOL)__unused visible {
    return !composi::ui::reopen();
}

@end

void composi::ui::quit() {
    stop_loop();
}

void composi::ui::bring_to_front() {
    [NSApp activateIgnoringOtherApps:YES];
    App *app = App::current();
    if (app == nullptr) {
        return;
    }
    NSWindow *found = nil;
    for (WindowElement const *element : app->windows()) {
        NSWindow *window = element->window();
        if (element->is_panel() || !(window.visible || window.miniaturized)) {
            continue;
        }
        // A minimized window has no place in the order, so it is behind the others.
        if (found == nil || (window.visible && (!found.visible || window.orderedIndex < found.orderedIndex))) {
            found = window;
        }
    }
    [found makeKeyAndOrderFront:nil]; // also for a minimized one
}

int composi::ui::run(NodeBuilder content) {
    @autoreleasepool {
        NSApplication *app = [NSApplication sharedApplication];
        app.mainMenu = make_main_menu();
        ComposiAppDelegate *delegate = [[ComposiAppDelegate alloc] init];
        app.delegate = delegate;
        App composition(std::move(content));
        composition.update_dock();
        start_notifications();
        // Before the menus and the views, for all windows and popovers.
        id const keys = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown
                                                              handler:^NSEvent *(NSEvent *event) {
                                                                  if (ShortcutElement::perform(event, event.window) || (is_escape(event) && (OverlayElement::escape(event.window) || App::current()->escape_panel(event.window)))) {
                                                                      return nil;
                                                                  }
                                                                  MenuBarElement::refresh_all();
                                                                  return event;
                                                              }];
        [app activateIgnoringOtherApps:YES];
        [app run];
        [NSEvent removeMonitor:keys];
        app.delegate = nil;
        save_all_settings();
    }
    return 0;
}
