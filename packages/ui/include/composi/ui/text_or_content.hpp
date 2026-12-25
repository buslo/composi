#pragma once

#include "composi/composition/node_builder.hpp"

#include <concepts>
#include <string>
#include <utility>

namespace composi::ui {

/// A text, or your own content: `"Sound"` or `[=] { Text("Sound"); Spacer(); Button("Reset", reset); }`.
/// What draws it sets the font and the color for both, and a Font or a Foreground in your content wins.
class TextOrContent {
public:
    TextOrContent() = default;
    TextOrContent(std::string text);
    TextOrContent(char const *text)
        : TextOrContent(std::string(text)) {}
    template <std::invocable F>
    TextOrContent(F content)
        : content_(std::move(content)) {}

    /// Declares the nodes. It is null for an empty text.
    NodeBuilder const &content() const {
        return content_;
    }

    /// The text, or an empty one for your own content.
    std::string const &text() const {
        return text_;
    }

private:
    std::string text_;
    NodeBuilder content_;
};

} // namespace composi::ui
