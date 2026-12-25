#include "composi/tui/screen.hpp"

#include "composi/composition/node.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace composi::tui {
namespace {

struct Line {
    std::string text; // with escape codes
    std::size_t width = 0;
};
using Lines = std::vector<Line>;

bool starts_character(char byte) {
    return (static_cast<unsigned char>(byte) & 0xC0U) != 0x80U;
} // UTF-8

Line styled(std::string const &text,
            std::string const &codes) {
    auto const width = static_cast<std::size_t>(std::ranges::count_if(text, starts_character));
    if (codes.empty()) {
        return {text, width};
    }
    return {codes + text + "\x1b[0m", width};
}

Lines layout(Element const &element,
             Element const *focus);

Lines layout_column(Element const &column,
                    Element const *focus) {
    Lines lines;
    for (Element const *child : column.children) {
        std::ranges::move(layout(*child, focus), std::back_inserter(lines));
    }
    return lines;
}

/// Puts the children side by side, with one space between them.
Lines layout_row(Element const &row,
                 Element const *focus) {
    Lines lines;
    std::size_t left = 0;
    for (Element const *child : row.children) {
        Lines const block = layout(*child, focus);
        lines.resize(std::max(lines.size(), block.size()));
        std::size_t right = left;
        for (std::size_t i = 0; i < block.size(); ++i) {
            lines[i].text += std::string(left - lines[i].width, ' ') + block[i].text;
            lines[i].width = left + block[i].width;
            right = std::max(right, lines[i].width);
        }
        left = right + 1;
    }
    return lines;
}

Lines layout(Element const &element,
             Element const *focus) {
    std::string codes;
    if (element.bold) {
        codes += "\x1b[1m";
    }
    if (element.dim) {
        codes += "\x1b[2m";
    }
    if (&element == focus) {
        codes += "\x1b[7m";
    }
    switch (element.kind) {
    case Element::Kind::Column:
        return layout_column(element, focus);
    case Element::Kind::Row:
        return layout_row(element, focus);
    case Element::Kind::Text:
        return {styled(element.text, codes)};
    case Element::Kind::Button:
        return {styled("[" + element.text + "]", codes)};
    case Element::Kind::TextField:
        if (element.text.empty()) {
            return {styled("> " + element.placeholder, codes + "\x1b[2m")};
        }
        return {styled("> " + element.text, codes)};
    }
    return {};
}

void collect_focusable(Element const &element,
                       std::vector<Element *> &found) {
    for (Element *child : element.children) {
        if (child->focusable()) {
            found.push_back(child);
        }
        collect_focusable(*child, found);
    }
}

} // namespace

PlatformHandle Screen::create(Node const &node,
                              PlatformHandle) {
    auto *element = new Element; // destroy() deletes it, and arrange() puts it in its parent
    node.apply(element);
    return element;
}

void Screen::update(PlatformHandle handle,
                    Node const &node) {
    // Only a container has children, and its apply() keeps them.
    node.apply(handle);
}

void Screen::destroy(PlatformHandle handle) {
    auto *element = static_cast<Element *>(handle);
    if (focus_ == element) {
        focus_ = nullptr;
    }
    delete element;
}

void Screen::arrange(PlatformHandle parent,
                     std::span<PlatformHandle const> children) {
    Element &target = parent != nullptr ? *static_cast<Element *>(parent) : root_;
    target.children.clear();
    for (PlatformHandle child : children) {
        target.children.push_back(static_cast<Element *>(child));
    }
}

std::string Screen::render() {
    std::string output = "\x1b[H"; // the top left corner
    for (Line const &line : layout(root_, focused())) {
        output += line.text + "\x1b[K\r\n"; // clears the rest of the line
    }
    return output + "\x1b[J"; // clears the rest of the screen
}

void Screen::press(std::string_view key) {
    if (key == "\t" || key == "\x1b[B" || key == "\x1b[C") {
        move_focus(1);
        return;
    }
    if (key == "\x1b[Z" || key == "\x1b[A" || key == "\x1b[D") {
        move_focus(-1);
        return;
    }
    Element *target = focused();
    if (target == nullptr) {
        return;
    }
    bool const is_button = target->kind == Element::Kind::Button;
    if (key == "\r" || key == "\n" || (is_button && key == " ")) {
        target->on_enter();
        return;
    }
    if (is_button) {
        return;
    }
    std::string text = target->text;
    if (key == "\x7f" || key == "\b") {
        while (!text.empty() && !starts_character(text.back())) {
            text.pop_back();
        }
        if (!text.empty()) {
            text.pop_back();
        }
    } else if (static_cast<unsigned char>(key.front()) >= ' ') {
        text += key;
    }
    target->on_edit(std::move(text));
}

std::vector<Element *> Screen::focusable() const {
    std::vector<Element *> found;
    collect_focusable(root_, found);
    return found;
}

Element *Screen::focused() {
    auto const all = focusable();
    if (all.empty()) {
        return nullptr;
    }
    auto const it = std::ranges::find(all, focus_);
    focus_index_ = it != all.end() ? static_cast<std::size_t>(it - all.begin()) : std::min(focus_index_, all.size() - 1);
    focus_ = all[focus_index_];
    return focus_;
}

void Screen::move_focus(int step) {
    if (focused() == nullptr) {
        return;
    }
    auto const all = focusable();
    focus_index_ = (focus_index_ + all.size() + static_cast<std::size_t>(step)) % all.size();
    focus_ = all[focus_index_];
}

} // namespace composi::tui
