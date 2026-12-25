#pragma once

#include "visual.hpp"

#include "composi/layout/element.hpp"
#include "composi/ui/widgets.hpp"

#include <optional>
#include <string>

namespace composi::ui {

struct TextStyle {
    double size = 13;
    Weight weight = Weight::Regular;
    std::optional<Color> color;
    bool operator==(TextStyle const &) const = default;
};

/// The font of the system in this style.
com_ptr<IDWriteTextFormat3> text_format(TextStyle const &style);
int native(Weight weight);

/// The style that the modifiers around the current node set. Read it in update(), because a modifier on the right comes after the call.
TextStyle current_text_style();

/// The lines of a text at one width.
struct TextLines {
    com_ptr<IDWriteTextLayout> all;  // without the last line if the text is longer than its limit of lines
    com_ptr<IDWriteTextLayout> last; // the last line with "…" at its end, or null
    double last_top = 0;
    Size size;
};
TextLines break_lines(std::wstring const &text,
                      TextStyle const &style,
                      int max_lines,
                      double width);

/// An element that has a text or a name for a screen reader, but no event.
class Described {
public:
    virtual ~Described() = default;
    std::string label; // replaces the text

    /// Without a description, a screen reader ignores the element.
    std::string description() const {
        return label.empty() ? own_text() : label;
    }

protected:
    virtual std::string own_text() const {
        return "";
    }
};

/// Measures and draws with the same DirectWrite layout, so the frame always fits the text.
class TextElement : public layout::Element, public Visual, public Described {
public:
    void set(std::string const &text,
             TextStyle const &style,
             int max_lines);

    wuc::ContainerVisual visual() const override {
        return surface_.sprite();
    }
    void redraw() override;

protected:
    /// Empty for a text that only takes space.
    std::string own_text() const override {
        return !style_ || !style_->color || style_->color->alpha > 0 ? text_ : "";
    }

    Size pick_size(Proposal proposal) override;
    bool keeps_alignment() const override {
        return true;
    }
    double bleed() const override {
        return 2;
    } // some letters go a little past their frame
    void placed(Motion motion) override;

private:
    /// The sizes stay valid until set() changes the text, because DirectWrite is the slow part of a layout.
    /// The layout asks for three widths: all the space, the smallest one, and the one that the text gets.
    struct Measured {
        double width = 0;
        Size size;
    };
    std::optional<Size> ideal_;
    std::optional<Measured> smallest_;
    std::optional<Measured> last_;

    Size size_at(double width) const {
        return break_lines(
                  wide_,
                  *style_,
                  max_lines_,
                  width)
           .size;
    }

    std::string text_;
    std::wstring wide_;
    std::optional<TextStyle> style_;
    int max_lines_ = kUnlimited;
    Surface surface_;
    Size drawn_size_;
    double drawn_scale_ = 0; // 0 if the picture is old
};

} // namespace composi::ui
