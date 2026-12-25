#pragma once

#include <functional>
#include <string>
#include <vector>

namespace composi::tui {

/// The platform object of the terminal. A Node writes its values to it.
struct Element {
    enum class Kind { Column,
                      Row,
                      Text,
                      Button,
                      TextField };

    Kind kind = Kind::Column;
    std::string text = {};
    std::string placeholder = {};
    bool bold = false;
    bool dim = false;
    std::function<void()> on_enter = {};
    std::function<void(std::string)> on_edit = {};
    std::vector<Element *> children = {};

    bool focusable() const { return kind == Kind::Button || kind == Kind::TextField; }
};

} // namespace composi::tui
