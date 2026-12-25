#pragma once

#include "composi/composition/local.hpp"
#include "composi/composition/node_builder.hpp"

#include <initializer_list>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

/// A style is a color or a material. A key is a name for a style, and a Theme gives the key its value.
namespace composi::ui {

/// An sRGB color. Each component is between 0 and 1.
struct Color {
    double red = 0;
    double green = 0;
    double blue = 0;
    double alpha = 1;
    bool operator==(Color const &) const = default;

    /// Fills a rectangle: `Background{gray}`.
    operator NodeBuilder() const;
};

/// The place in the system that has this material. It decides how much of the color behind the material is visible.
enum class MaterialKind {
    Window,
    Sidebar,
    TitleBar,
    Header,
    Menu,
    Popover,
    Sheet,
    Hud
};

/// The part of the screen that a material blurs.
enum class Blend {
    BehindWindow, // the desktop and the other windows
    WithinWindow
}; // the elements behind it in the same window

/// The light or the dark look of the system.
enum class Appearance {
    Light,
    Dark
};

/// The blur effect of the system: `Background{Material{MaterialKind::Sidebar}}`.
/// It becomes a plain color if the user turns off the transparency in the system settings.
struct Material {
    MaterialKind kind = MaterialKind::Window;
    Blend blend = Blend::BehindWindow;

    /// Without a value, it follows the system. Set it if the colors of the text do not follow the system.
    std::optional<Appearance> appearance = {};
    bool operator==(Material const &) const = default;

    /// Fills a rectangle.
    operator NodeBuilder() const;
};

using Paint = std::variant<Color, Material>;

/// The name of a style. Declare it at namespace scope with its default value, and use it in place of the value:
///   namespace styles::foreground { inline ColorKey const primary{Color{0.1, 0.1, 0.1}}; }
///   Text("a") | Foreground{styles::foreground::primary};
template <class T>
class StyleKey : public Local<T> {
public:
    using Local<T>::Local;

    /// Fills a rectangle: `Background{styles::background::sidebar}`.
    operator NodeBuilder() const;
};

/// A key for a text, an icon, a border, or a fill.
using ColorKey = StyleKey<Color>;

/// A key for a fill only, because its value can be a material.
using PaintKey = StyleKey<Paint>;

/// A Color or a ColorKey.
class ColorStyle {
public:
    ColorStyle(Color color = {})
        : value_(color) {}
    ColorStyle(double red,
               double green,
               double blue,
               double alpha = 1)
        : value_(Color{
              red,
              green,
              blue,
              alpha,
          }) {}
    ColorStyle(ColorKey const &key)
        : value_(&key) {}

    /// The color in the nearest theme.
    Color current() const;

private:
    std::variant<Color, ColorKey const *> value_;
};

/// A Color, a Material, or a key.
class PaintStyle {
public:
    PaintStyle(Color color)
        : value_(color) {}
    PaintStyle(Material material)
        : value_(material) {}
    PaintStyle(ColorKey const &key)
        : value_(&key) {}
    PaintStyle(PaintKey const &key)
        : value_(&key) {}

    /// The color or the material in the nearest theme.
    Paint current() const;

private:
    std::variant<Color, Material, ColorKey const *, PaintKey const *> value_;
};

/// The values of some keys. The other keys keep the value from outside, or their default:
///   Theme const dark{
///       {styles::foreground::primary, Color{1, 1, 1}},
///       {styles::background::sidebar, Material{MaterialKind::Sidebar}},
///   };
class Theme {
public:
    struct Entry {
        LocalValue value;
        Entry(ColorKey const &key,
              Color color)
            : value(key.with(color)) {}
        Entry(PaintKey const &key,
              Paint paint)
            : value(key.with(paint)) {}
    };

    Theme(std::initializer_list<Entry> entries);

    std::vector<LocalValue> const &values() const {
        return values_;
    }

private:
    std::vector<LocalValue> values_;
};

/// Declares `content` with the values of `theme`: `ProvideTheme(*is_dark ? dark : light, [] { ... })`.
/// The nearest theme wins, separately for each key. A key gets its value at the element that uses it.
void ProvideTheme(Theme const &theme,
                  NodeBuilder content);

} // namespace composi::ui
