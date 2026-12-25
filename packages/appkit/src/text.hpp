#pragma once

#include "accessibility.hpp"
#include "visual.hpp"

#include "composi/layout/element.hpp"
#include "composi/ui/widgets.hpp"

#include <optional>
#include <string>

@class ComposiTextLayer;

namespace composi::ui {

struct TextStyle {
    double size = 13;
    Weight weight = Weight::Regular;
    std::optional<Color> color;
    bool operator==(TextStyle const &) const = default;
};

NSFont *native_font(TextStyle const &style);

/// The color of the text. Without a color, it follows the light or dark appearance.
NSColor *native_color(TextStyle const &style);

/// An empty string if `text` is not UTF-8.
NSString *native_string(std::string const &text);

/// Measures and draws with the same Core Text data, so the frame always fits the text.
class TextElement : public layout::Element, public Visual, public LayerAccessibility {
public:
    TextElement();
    ~TextElement() override;

    void set(std::string const &text,
             TextStyle const &style,
             int max_lines);

    NSAccessibilityRole native_role() const override {
        return NSAccessibilityStaticTextRole;
    }

    CALayer *layer() const override;
    bool keeps_alignment() const override {
        return true;
    }
    void appearance_changed() override;

protected:
    /// Empty for a text that only takes space.
    std::string own_text() const override {
        return !style_ || !style_->color || style_->color->alpha > 0 ? text_ : "";
    }

    Size pick_size(Proposal proposal) override;

private:
    /// Asks Core Text for the size at one width.
    Size size_at(double width) const;

    /// The sizes stay valid until set() changes the text, because Core Text is the slow part of a layout.
    /// The layout asks for three widths: all the space, the smallest one, and the one that the text gets.
    struct Measured {
        double width = 0;
        Size size;
    };
    std::optional<Size> ideal_;
    std::optional<Measured> smallest_;
    std::optional<Measured> last_;

    std::string text_;
    std::optional<TextStyle> style_;
    int max_lines_ = kUnlimited;
    ComposiTextLayer *layer_;
};

} // namespace composi::ui
