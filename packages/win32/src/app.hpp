#pragma once

#include "composi/composition/composition.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/layout/tree.hpp"
#include "composi/reactive/state.hpp"
#include "composi/ui/platform/app_content.hpp"

#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace composi::ui {

class WindowElement;

/// The composition of a whole app. It drains in the message loop when a State changes, and then does the layout of each window.
class App {
public:
    explicit App(NodeBuilder content);
    ~App();
    App(App const &) = delete;
    App &operator=(App const &) = delete;

    /// The app that is alive, or null.
    static App *current();

    /// Shows the windows, and returns after the last one closes.
    void run();

    /// Applies the pending changes and does the layout. In run(), it also shows the new windows, and ends the loop when no window is open and there is no SystemTray.
    void update();

    /// True while update() runs.
    bool is_updating() const {
        return updating_;
    }

    /// Call it after each scroll. It asks for the new items of the lazy stacks, and finds the elements below the pointer again.
    void scrolled(WindowElement &window);

    /// Call it after a change of the system settings.
    void refresh_system() const {
        system_.refresh();
    }

    /// Also the open panels of a SystemTray.
    std::vector<WindowElement *> windows();

    /// The menus of the MenuBar. The windows show them, because Windows has no bar at the top of the screen.
    using Menus = std::vector<std::pair<std::string, NodeBuilder>>;
    void set_menus(Menus menus);

    /// Subscribes the component that calls it.
    Menus const &menus() const {
        *menu_version_;
        return menus_;
    }
    Menus const &menus_now() const {
        return menus_;
    }

private:
    void update_layout();
    bool request_items();

    bool has_tray();
    bool has_open_window();

    /// Accepts a Window, a MenuBar, and a SystemTray only at the top, and other elements only in a Window.
    class WindowTree : public layout::Tree {
    public:
        PlatformHandle create(Node const &node,
                              PlatformHandle parent) override;
        void will_remove(PlatformHandle handle) override;

        /// Call it after each drain.
        void clear_new() {
            new_.clear();
        }
        void destroy(PlatformHandle handle) override;

    private:
        std::unordered_set<PlatformHandle> new_; // the elements of this drain
    };

    Menus menus_;
    State<int> menu_version_{0};
    SystemValues system_;
    WindowTree tree_;
    Composition composition_;
    bool updating_ = false; // a new native window reports its size during an update
    bool requesting_items_ = false;
    bool running_ = false;

    friend void schedule_update();
};

} // namespace composi::ui
