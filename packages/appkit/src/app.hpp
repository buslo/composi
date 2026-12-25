#pragma once

#include "composi/composition/composition.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/layout/tree.hpp"
#include "composi/ui/platform/app_content.hpp"

#import <AppKit/AppKit.h>

#include <unordered_set>
#include <vector>

namespace composi::ui {

class WindowElement;

/// The composition of a whole app. It drains on the main queue when a State changes, and then does the layout of each window.
class App {
public:
    explicit App(NodeBuilder content);
    ~App();
    App(App const &) = delete;
    App &operator=(App const &) = delete;

    /// The app that is alive, or null.
    static App *current();

    /// Applies the pending changes and does the layout. If NSApp runs, it also shows the new windows,
    /// and stops NSApp when no window is open.
    void update();

    /// True while update() runs.
    bool is_updating() const {
        return updating_;
    }

    /// True while update() asks for the items of each LazyColumn and LazyRow. It then drains by itself.
    bool is_requesting_items() const {
        return requesting_items_;
    }

    /// Reports a new focus to the app. During an update it does nothing, because the update reports the result at its end.
    static void focus_moved();

    /// Call it after a change of the system settings.
    void refresh_system() const {
        system_.refresh();
    }

    std::vector<WindowElement *> windows();

private:
    void update_layout();
    bool request_items();

    /// Accepts a Window and a MenuBar only at the top, and other elements only in a Window.
    class WindowTree : public layout::Tree {
    public:
        PlatformHandle create(Node const &node,
                              PlatformHandle parent) override;
        void will_remove(PlatformHandle handle) override;
        void destroy(PlatformHandle handle) override;

        /// Call it after each drain.
        void clear_new() {
            new_.clear();
        }

    private:
        std::unordered_set<PlatformHandle> new_; // the elements of this drain
        PlatformHandle leaving_ = nullptr;       // from will_remove() to its destroy()
    };

    SystemValues system_;
    WindowTree tree_;
    Composition composition_;
    NSPoint next_place_ = NSZeroPoint;
    bool updating_ = false; // a new native window reports its size during an update
    bool requesting_items_ = false;
};

} // namespace composi::ui
