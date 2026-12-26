#include "app.hpp"

#include "app_info.hpp"
#include "focus.hpp"
#include "global_shortcut.hpp"
#include "graphics.hpp"
#include "loop.hpp"
#include "menu.hpp"
#include "notification.hpp"
#include "open.hpp"
#include "presentation.hpp"
#include "scroll.hpp"
#include "text_input.hpp"
#include "transition.hpp"
#include "tray.hpp"
#include "window.hpp"

#include "composi/layout/lazy_stack.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/ui/platform/platform.hpp"
#include "composi/ui/run.hpp"

#include <algorithm>
#include <atomic>
#include <stdexcept>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

App *g_current = nullptr;
DWORD g_ui_thread = 0;

/// The new items of a lazy stack can be smaller than the estimate, and then more items are visible. Two passes are usual.
constexpr int kMaxItemPasses = 10;

std::atomic<bool> g_scheduled{false};

} // namespace

/// Updates the app that is alive in the next turn of the loop. Another thread can call it.
void schedule_update() {
    if (GetCurrentThreadId() == g_ui_thread && g_current != nullptr && g_current->requesting_items_) {
        return; // that update drains by itself
    }
    if (g_scheduled.exchange(true)) {
        return;
    }
    run_later([] {
        g_scheduled = false; // before the drain, so that no later write gets lost
        if (App *app = App::current()) {
            app->update();
        }
    });
}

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
    begin_exit(*static_cast<layout::Element *>(handle));
}

void App::WindowTree::destroy(PlatformHandle handle) {
    new_.erase(handle); // another element can get the same address
    Tree::destroy(handle);
}

App::App(NodeBuilder content)
    : composition_(system_.around(std::move(content)), tree_) {
    start_loop_messages();
    g_ui_thread = GetCurrentThreadId();
    Graphics::get().lost = [] {
        run_later([] {
            if (App *app = App::current()) {
                for (WindowElement *window : app->windows()) {
                    window->redraw();
                }
            }
        });
    };
    g_current = this; // before the first run, because a MenuBar gives its menus to the app
    composition_.mount();
    set_recompose_listener(schedule_update);
}

App::~App() {
    set_recompose_listener({});
    g_current = nullptr;
}

App *App::current() {
    return g_current;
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

bool App::has_tray() {
    return std::ranges::any_of(tree_.root().children(), [](layout::Element *child) {
        return dynamic_cast<TrayIconElement *>(child) != nullptr;
    });
}

bool App::has_open_window() {
    return std::ranges::any_of(windows(), [](WindowElement const *window) {
        return !window->is_panel() && window->is_open();
    });
}

void App::set_menus(Menus menus) {
    menus_ = std::move(menus);
    menu_version_ = menu_version_.peek() + 1;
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

void App::scrolled(WindowElement &window) {
    if (!updating_) {
        ScrollElement::request_items(); // this writes a State, so an update follows
        window.report_hover();
    }
}

void App::update() {
    if (updating_) {
        return;
    }
    updating_ = true;
    update_layout();
    for (int pass = 0; pass < kMaxItemPasses && request_items(); ++pass) {
        update_layout();
    }
    auto const all = windows();
    for (WindowElement *window : all) {
        if (running_) {
            window->show_once();
        }
    }
    OverlayElement::move_focus(); // before the State of a Focused, because that one wins
    FocusElement::apply_all();
    FocusElement::report_all();
    ScrollElement::request_items(); // the focus can be in another item now, and then one more update follows
    for (WindowElement *window : all) {
        window->report_hover(); // an element can move to the pointer or away from it
        window->update_focus_ring();
    }
    TextBoxElement::paint_all();
    updating_ = false;
    if (running_ && !has_tray() && !has_open_window()) {
        PostQuitMessage(0);
    }
}

void App::run() {
    running_ = true;
    schedule_update();
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    running_ = false;
}

void quit() {
    PostQuitMessage(0);
}

void bring_to_front() {
    App *app = App::current();
    if (app == nullptr) {
        return;
    }
    auto const all = app->windows();
    for (HWND window = GetTopWindow(nullptr); window != nullptr; window = GetWindow(
                                                                    window,
                                                                    GW_HWNDNEXT)) { // the front one is first
        bool const is_ours = std::ranges::any_of(all, [=](WindowElement const *element) {
            return element->handle() == window && !element->is_panel() && element->is_open();
        });
        if (is_ours && IsWindowVisible(window) != FALSE) {
            if (IsIconic(window) != FALSE) {
                ShowWindow(window, SW_RESTORE);
            }
            SetForegroundWindow(window);
            return;
        }
    }
}

int run(NodeBuilder content) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); // fails if a manifest did it already
    register_app();
    if (!start_opening()) {
        return 0;
    }
    App app(std::move(content));
    open_arguments();
    app.run();
    clear_notifications();
    save_all_settings();
    return 0;
}

} // namespace composi::ui
