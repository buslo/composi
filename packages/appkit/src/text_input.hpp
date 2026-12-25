#pragma once

#include "text.hpp"
#include "visual.hpp"

#include "composi/layout/element.hpp"
#include "composi/ui/widgets.hpp"

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

@class ComposiFieldDelegate;
@class ComposiSelectableView;
@class ComposiTextView;

namespace composi::ui {

/// The part that TextField and TextEditor share: the text goes from the State to the view, and back.
class TextInputElement : public layout::Element, public Visual {
public:
    /// `text` is the committed value of `state`.
    void set(State<std::string> const &state,
             std::string const &text,
             std::function<void()> on_submit);

    /// The user changed the text in the view.
    void changed(NSString *text);

    /// The user pressed Enter. Returns false if there is no on_submit, and then the view handles the key.
    bool submit();

    CALayer *layer() const override {
        return view().layer;
    }

protected:
    virtual NSString *shown() const = 0;

    /// Replaces the text of the view. `undo` is true if Undo can bring the old text back.
    virtual void show(NSString *text,
                      bool undo) = 0;

private:
    void show_if_new(std::string const &text,
                     bool undo);

    std::optional<State<std::string>> state_;
    std::function<void()> on_submit_;
};

/// An NSTextField, or an NSSecureTextField, without a border, a background, and a focus ring.
class TextFieldElement : public TextInputElement {
public:
    explicit TextFieldElement(bool secure);
    ~TextFieldElement() override;

    void set_style(std::string const &placeholder,
                   TextStyle const &style,
                   bool align_right);
    NSView *view() const override;
    NSView *focus_view() const override {
        return view_.enabled ? view_ : nil;
    }
    void set_enabled(bool enabled);
    void placed() override;

protected:
    Size pick_size(Proposal proposal) override;
    NSString *shown() const override;
    void show(NSString *text,
              bool undo) override;

private:
    NSTextField *view_;
    ComposiFieldDelegate *delegate_;
};

/// An NSTextView in an NSScrollView, without a border, a background, and a focus ring.
class TextEditorElement : public TextInputElement {
public:
    TextEditorElement();
    ~TextEditorElement() override;

    std::optional<int> max_lines;

    void set_style(std::string const &placeholder,
                   TextStyle const &style);
    NSView *text_view() const;
    NSView *view() const override {
        return scroll_;
    }
    NSView *focus_view() const override;
    void set_enabled(bool enabled);
    void placed() override;

protected:
    Size pick_size(Proposal proposal) override;
    NSString *shown() const override;
    void show(NSString *text,
              bool undo) override;

private:
    double height_at(double width) const;
    void set_text_width(double width) const;

    NSScrollView *scroll_;
    ComposiTextView *view_;
};

/// The element of SelectableText: an NSTextView that nobody can edit. It has no scroll view, so a scroll goes to the Scroll around it.
class SelectableTextElement : public layout::Element, public Visual {
public:
    SelectableTextElement();
    ~SelectableTextElement() override;

    void set(std::string const &text,
             TextStyle const &style);

    NSView *view() const override;
    CALayer *layer() const override {
        return view().layer;
    }
    void placed() override;

protected:
    Size pick_size(Proposal proposal) override;

private:
    std::optional<TextStyle> style_;
    std::vector<std::pair<double, Size>> sizes_; // by width, until the text changes. The layout asks for a few widths each time
    ComposiSelectableView *view_;
};

} // namespace composi::ui
