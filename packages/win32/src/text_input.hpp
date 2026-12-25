#pragma once

#include "text.hpp"
#include "visual.hpp"

#include "composi/layout/element.hpp"
#include "composi/reactive/state.hpp"
#include "composi/ui/widgets.hpp"

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace composi::ui {

class TextHost;

/// A text that the user can select. A RichEdit control without a window does the edit work: the cursor, the selection,
/// the input methods, and Undo. It draws into our surface, so a clip, an opacity, and a scroll apply to it.
class TextBoxElement : public layout::Element, public Visual {
public:
    enum class Kind {
        Field,  // one line
        Secure, // the same for a password
        Editor,
        Selectable
    }; // nobody can edit it

    // For a screen reader.
    std::string label;
    std::string hint;

    Kind kind() const {
        return kind_;
    }
    bool is_enabled() const {
        return enabled_;
    }
    void set_enabled(bool enabled);

    /// With "\n" between the lines.
    std::wstring text() const;
    /// The gray text of an empty input.
    std::wstring const &placeholder() const {
        return placeholder_;
    }
    /// The lines that the control breaks the text into.
    int line_count() const;

    /// Replaces the whole text as if the user did it.
    void replace_text(std::wstring const &text);

    /// The user changed the text.
    virtual void changed() {}

    wuc::ContainerVisual visual() const override {
        return visual_;
    }
    Hits hits() const override {
        return Hits::All;
    }
    bool takes_press() const override {
        return true;
    }
    bool lets_drag_out() const override {
        return false;
    }
    bool press(Pointer const &pointer) override;
    void drag(Pointer const &pointer) override;
    void release(Pointer const &pointer) override;
    bool secondary_press(Pointer const &pointer) override;
    bool wheel(Point distance,
               bool smooth) override;
    std::optional<CursorShape> cursor(Point) const override {
        return CursorShape::Text;
    }

    bool accepts_focus() const override {
        return enabled_;
    }
    bool is_tab_stop() const override {
        return enabled_ && kind_ != Kind::Selectable;
    }
    void focus_changed(bool focused) override;
    bool takes_key(KeyPress const &press) const override;
    std::optional<LRESULT> text_message(MSG const &message) override;
    void redraw() override;

    /// The drop target of the control, for a text from another place.
    com_ptr<IDropTarget> drop_target() const;

    /// Draws each text that changed. The app calls it at the end of an update.
    static void paint_all();

    TextBoxElement(TextBoxElement const &) = delete;

protected:
    explicit TextBoxElement(Kind kind);
    ~TextBoxElement() override;

    void set_look(std::string const &placeholder,
                  TextStyle const &style,
                  bool align_right);

    /// Replaces the text and forgets the old one, also for Undo.
    void reset_text(std::wstring const &text);

    /// The size of the text in points, if it wraps at `width`.
    Size measure_text(double width) const;
    double line_height() const;

    bool keeps_alignment() const override {
        return false;
    }
    void placed(Motion motion) override;

private:
    friend class TextHost;

    LRESULT send(UINT message,
                 WPARAM wparam = 0,
                 LPARAM lparam = 0) const;
    void send_pointer(UINT message,
                      Pointer const &pointer);
    void sync_place(); // a scroll moves the control without a layout
    void paint();
    void need_paint();
    void update_caret();

    Kind kind_;
    bool enabled_ = true;
    TextStyle style_;
    bool align_right_ = false;
    std::wstring placeholder_;
    com_ptr<TextHost> host_;
    wuc::ContainerVisual visual_ = Graphics::get().compositor().CreateContainerVisual();
    Surface surface_;
    wuc::SpriteVisual caret_ = Graphics::get().compositor().CreateSpriteVisual();
    bool caret_is_shown_ = false;
    RECT caret_rect_{}; // in the pixels of the window
    RECT synced_{};     // the frame that the control knows
    bool dirty_ = true;
    bool is_quiet_ = false;                              // the app changes the text, and not the user
    mutable std::vector<std::pair<double, Size>> sizes_; // by width, until the text changes. The layout asks for a few widths each time
    mutable double sizes_scale_ = 0;
};

/// The part that TextField and TextEditor share: the text goes from the State to the control, and back.
class TextInputElement : public TextBoxElement {
public:
    using TextBoxElement::TextBoxElement;

    /// `text` is the committed value of `state`.
    void set(State<std::string> const &state,
             std::string const &text,
             std::function<void()> on_submit);
    void set_style(std::string const &placeholder,
                   TextStyle const &style,
                   bool align_right) {
        set_look(
           placeholder,
           style,
           align_right);
    }

    void changed() override;
    bool key(KeyPress const &press) override;

private:
    void show_if_new(std::string const &text,
                     bool undo);

    std::optional<State<std::string>> state_;
    std::function<void()> on_submit_;
};

class TextFieldElement : public TextInputElement {
public:
    explicit TextFieldElement(bool secure)
        : TextInputElement(secure ? Kind::Secure : Kind::Field) {}

protected:
    Size pick_size(Proposal proposal) override;
};

class TextEditorElement : public TextInputElement {
public:
    TextEditorElement()
        : TextInputElement(Kind::Editor) {}
    std::optional<int> max_lines;

protected:
    Size pick_size(Proposal proposal) override;
};

/// The element of SelectableText.
class SelectableTextElement : public TextBoxElement {
public:
    SelectableTextElement()
        : TextBoxElement(Kind::Selectable) {}
    void set(std::string const &text,
             TextStyle const &style);

protected:
    Size pick_size(Proposal proposal) override;
};

} // namespace composi::ui
