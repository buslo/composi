#pragma once

#include "app.hpp"
#include "window.hpp"

#include "composi/ui/run.hpp"
#include "composi/ui/widgets.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

/// A real window that is not on the screen, a pointer, and a keyboard.
namespace composi::ui {

inline constexpr Frame kWindow{
    .width = kInfinity,
    .height = kInfinity,
    .align = {Align::Start, Align::Start},
};

/// An app with one window of 200 x 100 points. The window does not show, because the message loop does not run.
struct Fixture {
    App app;
    explicit Fixture(NodeBuilder content,
                     WindowOptions options = {.width = 200, .height = 100})
        : app([=] {
              Window(
                 options,
                 content);
          }) {
        // A new thread starts with the keys that are down on the real keyboard, and RichEdit reads them.
        BYTE keys[256] = {};
        SetKeyboardState(keys);
        app.update();
    }

    WindowElement &window() {
        return *app.windows().at(0);
    }

    void click(Point at,
               int clicks = 1) {
        window().pointer_pressed(at, clicks);
        window().pointer_released(at);
        app.update();
    }
    void move(Point at) {
        window().pointer_moved(at);
        app.update();
    }
    void press_drag_release(std::vector<Point> const &way) {
        window().pointer_pressed(way.front());
        for (Point const at : way) {
            window().pointer_moved(at);
        }
        window().pointer_released(way.back());
        app.update();
    }

    /// Sends a key as the window does, with the message that a text input needs.
    bool key(KeyPress const &press,
             WPARAM code = 0) {
        bool const used = window().key_pressed(
           press,
           {
               window().handle(),
               WM_KEYDOWN,
               code,
               1,
               0,
               {},
           });
        app.update();
        return used;
    }
    void type(std::wstring const &text) {
        for (wchar_t const letter : text) {
            SendMessageW(
               window().handle(),
               WM_CHAR,
               letter,
               1);
        }
        app.update();
    }

    /// The visuals of one kind, in the paint order.
    template <class T>
    std::vector<T *> all() {
        std::vector<T *> found;
        collect(window(), found);
        return found;
    }

private:
    template <class T>
    static void collect(layout::Element const &element,
                        std::vector<T *> &found) {
        for (layout::Element *child : element.children()) {
            if (auto *match = dynamic_cast<T *>(child)) {
                found.push_back(match);
            }
            collect(*child, found);
        }
    }
};

} // namespace composi::ui
