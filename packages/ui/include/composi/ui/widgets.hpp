#pragma once

#include "composi/layout/containers.hpp"    // IWYU pragma: export
#include "composi/layout/lazy_stack.hpp"    // IWYU pragma: export
#include "composi/layout/modifiers.hpp"     // IWYU pragma: export
#include "composi/ui/accessibility.hpp"     // IWYU pragma: export
#include "composi/ui/animation.hpp"         // IWYU pragma: export
#include "composi/ui/clipboard.hpp"         // IWYU pragma: export
#include "composi/ui/controls.hpp"          // IWYU pragma: export
#include "composi/ui/draft.hpp"             // IWYU pragma: export
#include "composi/ui/drag_drop.hpp"         // IWYU pragma: export
#include "composi/ui/effects.hpp"           // IWYU pragma: export
#include "composi/ui/file_dialog.hpp"       // IWYU pragma: export
#include "composi/ui/input.hpp"             // IWYU pragma: export
#include "composi/ui/kept_alive.hpp"        // IWYU pragma: export
#include "composi/ui/list.hpp"              // IWYU pragma: export
#include "composi/ui/load_more_row.hpp"     // IWYU pragma: export
#include "composi/ui/menu.hpp"              // IWYU pragma: export
#include "composi/ui/navigation.hpp"        // IWYU pragma: export
#include "composi/ui/notification.hpp"      // IWYU pragma: export
#include "composi/ui/open.hpp"              // IWYU pragma: export
#include "composi/ui/presentation.hpp"      // IWYU pragma: export
#include "composi/ui/search_field.hpp"      // IWYU pragma: export
#include "composi/ui/settings.hpp"          // IWYU pragma: export
#include "composi/ui/shape.hpp"             // IWYU pragma: export
#include "composi/ui/split_view.hpp"        // IWYU pragma: export
#include "composi/ui/state_flag.hpp"        // IWYU pragma: export
#include "composi/ui/style.hpp"             // IWYU pragma: export
#include "composi/ui/system_appearance.hpp" // IWYU pragma: export
#include "composi/ui/system_tray.hpp"       // IWYU pragma: export
#include "composi/ui/tab_view.hpp"          // IWYU pragma: export
#include "composi/ui/table.hpp"             // IWYU pragma: export
#include "composi/ui/toast.hpp"             // IWYU pragma: export
#include "composi/ui/toolbar.hpp"           // IWYU pragma: export
#include "composi/ui/undo.hpp"              // IWYU pragma: export
#include "composi/ui/window_metrics.hpp"    // IWYU pragma: export

#include "composi/composition/chain.hpp"
#include "composi/reactive/state.hpp"

#include <functional>
#include <limits>
#include <optional>
#include <string>

/// The widgets. This package declares them, and a platform package such as appkit or win32 draws them.
namespace composi::ui {

using namespace composi::layout;

/// A line on the inside of a shape. On a Path, its center is on the outline.
struct Border {
    ColorStyle color;
    double width = 1;
};

/// Paints a shape in the space that the parent offers: `Fill(RoundedRectangle{6}, {1, 0, 0})`. A Circle takes a square.
Chain Fill(Shape shape,
           Color color,
           std::optional<Border> border = {});

/// The same with a key or a material: `Fill(Capsule{}, Material{MaterialKind::Hud})`. A click goes through a material too.
Chain Fill(Shape shape,
           PaintStyle style,
           std::optional<Border> border = {});

/// How an image uses the space that the parent offers.
enum class Fit {
    ScaleDown, // its own size, or smaller if the space is smaller
    Contain,   // the largest size at which the whole image fits
    Cover,     // fills the space, and cuts the part that does not fit
    Stretch
}; // fills the space, and changes the proportions

/// An image file, such as a PNG, a JPEG, an SVG, or a PDF. An SVG and a PDF stay sharp at each size.
/// Foreground sets the `currentColor` of an SVG, so an icon has the color of the text next to it:
///   Image("icons/search.svg") | Frame{16, 16} | Foreground{gray}
/// A text that starts with "<svg" is the source of the image, and not a path.
/// A relative path starts in the resource folder of the app bundle.
/// Without a bundle, that is the folder of the program. A missing file takes no space and writes a line to the log.
Chain Image(std::string file,
            Fit fit = Fit::ScaleDown);

/// A text that wraps at the offered width. Font and Foreground set its style, and MaxLines limits its lines.
Chain Text(std::string text);

/// The same as Text, but the user can select a part of it and copy it. It has no MaxLines.
/// It takes the clicks, and a right click opens the menu of the system. Use it for a content, and a Text for a label.
Chain SelectableText(std::string text);

/// The window buttons of a WindowDragBox.
struct WindowDragBoxOptions {
    /// The place of the close, minimize, and zoom buttons in the box. With std::nullopt, the box only moves the window.
    /// On Windows, the buttons are always in the top right corner, and a box there keeps its content clear of them.
    /// If more than one box of a window has a place, the oldest box gets the buttons.
    /// `window_metrics.current().buttons` has their size.
    std::optional<Alignment> window_buttons = Alignment{Align::Start, Align::Center};
};

/// Moves the window when the user drags it, for a Window with `.title_bar = false`:
///   WindowDragBox([] { Text("My app"); }) | Frame{.height = 48};
/// It takes all the space that the parent offers. A button or an input inside it still gets its events.
/// In a window with a box, the top edge no longer moves the window.
Chain WindowDragBox(NodeBuilder content = {});
Chain WindowDragBox(WindowDragBoxOptions options,
                    NodeBuilder content = {});

/// The placeholder and the actions of a TextField.
struct TextFieldOptions {
    std::string placeholder = {}; // visible while the text is empty

    /// Runs on Enter. The field keeps the focus.
    std::function<void()> on_submit = {};
};

/// A native input for one line. It writes each change to `text`, and it shows each change of `text`:
///   State name{""};
///   TextField(name, {.placeholder = "Name"}) | Padding{8} | Background{...};
/// It has no border, no background, and no focus ring. Font and Foreground set its style. It takes the offered width.
Chain TextField(State<std::string> text,
                TextFieldOptions options = {});

/// The same as TextField for a password. It hides the text, and the user cannot copy it.
Chain SecureField(State<std::string> text,
                  TextFieldOptions options = {});

/// The placeholder and the actions of a TextEditor.
struct TextEditorOptions {
    std::string placeholder = {};

    /// Runs on Enter, and then only Shift and Enter make a new line. Without this function, Enter makes a new line.
    std::function<void()> on_submit = {};

    /// With a value, the input is as high as its text, from one line to this number of lines. It scrolls after that.
    /// Without a value, the input fills the space that the parent offers.
    std::optional<int> max_lines = {};
};

/// The same as TextField, for more than one line.
Chain TextEditor(State<std::string> text,
                 TextEditorOptions options = {});

/// The direction of a Scroll, and the end that it shows first.
struct ScrollOptions {
    /// Horizontal puts the children side by side, as in a Row. The scroll is then as high as its content,
    /// and a scroll in the other direction goes to the Scroll around it.
    Axis axis = Axis::Vertical;

    /// The end that is visible first. With Align::End, the scroll also stays at the end when the content grows,
    /// but only while the user is there. Use it for a chat or a log.
    Align start = Align::Start;
};

/// Scrolls its content up and down: `Scroll([=] { ... })`. The children go below each other, as in a Column.
/// It takes all the space that the parent offers. It creates all its content, so use a LazyColumn or a LazyRow in it for a long list.
Chain Scroll(NodeBuilder content);
Chain Scroll(ScrollOptions options,
             NodeBuilder content);

/// An edge of a Scroll.
enum class Edge {
    Top,
    Bottom
};

/// Keeps an edge of a Scroll free, and puts `content` there. The list scrolls behind it, and its first and last rows can still leave it:
///   Scroll([=] { ... }) | SafeAreaInset{Edge::Bottom, [=] { composer(); }}
/// The content gets the width of the scroll and picks its height. It has no background, and it blocks the clicks on the list behind it.
/// A second one on the same edge goes outside the first one. A number gives empty space: `SafeAreaInset{Edge::Top, 16}`.
/// It must come directly after a vertical Scroll, or after another SafeAreaInset. The layout of another element gives a std::logic_error.
struct SafeAreaInset {
    Edge edge;
    double length = 0;
    NodeBuilder content;

    SafeAreaInset(Edge e,
                  double l)
        : edge(e),
          length(l) {}
    SafeAreaInset(Edge e,
                  NodeBuilder c)
        : edge(e),
          content(std::move(c)) {}
};
Chain operator|(Chain chain,
                SafeAreaInset inset);

/// The thickness of the letters.
enum class Weight {
    Regular,
    Medium,
    Semibold,
    Bold
};

/// Sets the font of each text inside the element: `Column(...) | Font{.size = 13}`.
/// The nearest Font wins, separately for each member. An empty member sets nothing.
struct Font {
    std::optional<double> size = {};
    std::optional<Weight> weight = {};
};

/// Sets the color of each text and each icon inside the element: `Foreground{red}`, or `Foreground{key}` with a ColorKey.
/// The nearest one wins. The default follows the light or dark appearance.
struct Foreground {
    ColorStyle color;
};

inline constexpr int kUnlimited = std::numeric_limits<int>::max();

/// Sets the largest number of lines of each Text inside the element: `Text(title) | MaxLines{1}`.
/// The last line ends with "…" if the text is longer. The nearest one wins, and kUnlimited removes a limit from outside.
struct MaxLines {
    int lines = 1;
};

/// Runs `action` on a click, and on Space or Enter when the element has the focus.
/// As for a system button, Tab reaches it only if keyboard navigation is on in the system settings.
/// A click on a part without its own OnClick goes to the nearest one around it.
struct OnClick {
    std::function<void()> action;
};

/// Cuts the element and its clicks to a shape: `Image("me.png", Fit::Cover) | Frame{40, 40} | Clip{Circle{}}`.
struct Clip {
    Shape shape;
};

/// Connects the keyboard focus to a State. A write moves the focus, and a click or Tab writes the State:
///   State focused{true};
///   TextField(name) | Focused{focused};
/// For more than one input, use one State with the input that has the focus, or nothing:
///   State<std::optional<Field>> focus{Field::Name};
///   TextField(name) | Focused{focus, Field::Name};
///   TextField(mail) | Focused{focus, Field::Mail};
/// A State without its input keeps its value, so a new input that replaces the old one gets the focus.
struct Focused : StateFlag {
    using StateFlag::StateFlag;
};

/// Writes to a State if the pointer is on the element:
///   State hovered{false};
///   Text("row") | Background{[=] { if (*hovered) { Fill(Rectangle{}, gray); } }} | Hovered{hovered};
/// The app only reads this State. It is false while the window is not active. `Hovered{state, value}` works as for Focused.
/// A click still goes through the element.
struct Hovered : StateFlag {
    using StateFlag::StateFlag;
};

/// The time before the action of an OnHover.
struct OnHoverOptions {
    double delay = 0.1; // in seconds
};

/// Runs `action` one time after the pointer rests on the element. If the pointer leaves before the delay, nothing happens:
///   Text(mail.subject) | OnHover{[=] { preload(mail.id); }};
/// For a change of the look, use Hovered.
struct OnHover {
    std::function<void()> action;
    OnHoverOptions options = {};
};

Chain operator|(Chain chain,
                Font font);
Chain operator|(Chain chain,
                Foreground color);
Chain operator|(Chain chain,
                MaxLines max_lines);
Chain operator|(Chain chain,
                OnClick on_click);
Chain operator|(Chain chain,
                Clip clip);
Chain operator|(Chain chain,
                Focused focused);
Chain operator|(Chain chain,
                Hovered hovered);
Chain operator|(Chain chain,
                OnHover hover);

} // namespace composi::ui
