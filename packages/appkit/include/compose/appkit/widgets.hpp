#pragma once

#include "compose/appkit/shape.hpp"      // IWYU pragma: export
#include "compose/layout/containers.hpp" // IWYU pragma: export
#include "compose/layout/modifiers.hpp"  // IWYU pragma: export

#include "compose/composition/chain.hpp"
#include "compose/reactive/state.hpp"

#include <functional>
#include <optional>
#include <string>

/// The widgets of the AppKit platform. An element is a CALayer. Only an element with an event is an NSView.
namespace compose::appkit {

using namespace compose::layout;

/// An sRGB color. Each component is between 0 and 1.
struct Color {
    double red = 0;
    double green = 0;
    double blue = 0;
    double alpha = 1;
    bool operator==(Color const &) const = default;
};

/// A line on the inside of a shape. On a Path, its center is on the outline.
struct Border {
    Color color;
    double width = 1;
};

/// Paints a shape in the space that the parent offers: `Fill(RoundedRectangle{6}, {1, 0, 0})`. A Circle takes a square.
Chain Fill(Shape shape, Color color, std::optional<Border> border = {});

/// How an image uses the space that the parent offers.
enum class Fit { ScaleDown, // its own size, or smaller if the space is smaller
                 Contain,   // the largest size at which the whole image fits
                 Cover,     // fills the space, and cuts the part that does not fit
                 Stretch }; // fills the space, and changes the proportions

/// An image file, such as a PNG, a JPEG, or a PDF. A relative path starts in the resource folder of the app bundle.
/// Without a bundle, that is the folder of the program. A missing file takes no space and writes a line to the log.
Chain Image(std::string file, Fit fit = Fit::ScaleDown);

/// A text that wraps at the offered width. Font and TextColor set its style.
Chain Text(std::string text);

/// A label with a background that reacts to a click.
Chain Button(std::string label, std::function<void()> on_click);

struct TextFieldOptions {
    std::string placeholder = {}; // visible while the text is empty

    /// Runs on Enter. The field keeps the focus.
    std::function<void()> on_submit = {};
};

/// A native input for one line. It writes each change to `text`, and it shows each change of `text`:
///   State name{""};
///   TextField(name, {.placeholder = "Name"}) | Padding{8} | Background{...};
/// It has no border, no background, and no focus ring. Font and TextColor set its style. It takes the offered width.
Chain TextField(State<std::string> text, TextFieldOptions options = {});

struct TextEditorOptions {
    std::string placeholder = {};

    /// Runs on Enter, and then only Shift and Enter make a new line. Without this function, Enter makes a new line.
    std::function<void()> on_submit = {};

    /// With a value, the input is as high as its text, from one line to this number of lines. It scrolls after that.
    /// Without a value, the input fills the space that the parent offers.
    std::optional<int> max_lines = {};
};

/// The same as TextField, for more than one line.
Chain TextEditor(State<std::string> text, TextEditorOptions options = {});

struct ScrollOptions {
    /// The end that is visible first. With Align::End, the scroll also stays at the end when the content grows,
    /// but only while the user is there. Use it for a chat or a log.
    Align start = Align::Start;
};

/// Scrolls its content up and down: `Scroll([=] { ... })`. The children go below each other, as in a Column.
/// It takes all the space that the parent offers.
Chain Scroll(NodeBuilder content);
Chain Scroll(ScrollOptions options, NodeBuilder content);

enum class Weight { Regular,
                    Medium,
                    Semibold,
                    Bold };

/// Sets the font of each text inside the element: `Column(...) | Font{.size = 13}`.
/// The nearest Font wins, separately for each member. An empty member sets nothing.
struct Font {
    std::optional<double> size = {};
    std::optional<Weight> weight = {};
};

/// Sets the color of each text inside the element. The nearest one wins. The default follows the light or dark appearance.
struct TextColor {
    Color color;
};

/// Runs `action` on a click, and on Space or Enter when the element has the focus.
/// As for a system button, Tab reaches it only if keyboard navigation is on in the system settings.
/// This makes the element an NSView. A click on a part without its own OnClick goes to the nearest one around it.
struct OnClick {
    std::function<void()> action;
};

/// Cuts the element and its clicks to a shape: `Image("me.png", Fit::Cover) | Frame{40, 40} | Clip{Circle{}}`.
struct Clip {
    Shape shape;
};

Chain operator|(Chain chain, Font font);
Chain operator|(Chain chain, TextColor color);
Chain operator|(Chain chain, OnClick on_click);
Chain operator|(Chain chain, Clip clip);

} // namespace compose::appkit
