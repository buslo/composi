#pragma once

#include "win32.hpp"

#include "composi/ui/style.hpp"

#include <wincodec.h>

#include <functional>

namespace composi::ui {

/// The factories and the graphics device. All windows share them, and they live until the process ends.
class Graphics {
public:
    /// Makes them at the first call, which must be on the UI thread.
    static Graphics &get();

    wuc::Compositor const &compositor() const {
        return compositor_;
    }
    ID2D1Factory6 &d2d() const {
        return *d2d_;
    }
    IDWriteFactory7 &dwrite() const {
        return *dwrite_;
    }
    IWICImagingFactory &wic() const {
        return *wic_;
    }

    /// Something to draw on. A SpriteVisual shows it through a surface brush.
    wuc::CompositionDrawingSurface make_surface() const;

    /// Clears the surface, gives it a size in pixels, and draws on it. One unit of the context is one pixel.
    /// If the graphics card is gone, it takes the new one, and `lost` tells each element to draw again.
    void draw(wuc::CompositionDrawingSurface const &surface,
              SIZE pixels,
              std::function<void(ID2D1DeviceContext5 &)> const &paint);

    /// Counts the graphics devices. A bitmap of an old one does not work on the new one.
    unsigned generation() const {
        return generation_;
    }

    std::function<void()> lost;

private:
    Graphics();
    com_ptr<ID2D1Device> make_device() const;

    wuc::Compositor compositor_{nullptr};
    wuc::CompositionGraphicsDevice device_{nullptr};
    com_ptr<ID2D1Factory6> d2d_;
    com_ptr<IDWriteFactory7> dwrite_;
    com_ptr<IWICImagingFactory> wic_;
    unsigned generation_ = 1;
};

/// The light or dark mode of the apps in the system settings.
bool system_is_dark();

/// The color of a text without a Foreground, on a window that follows the system.
Color default_text_color();
Color window_color();

/// False if the user turned off "Animation effects" in the system settings.
bool motion_is_on();

/// False if the user turned off "Transparency effects" in the system settings.
bool transparency_is_on();

WinColor native(Color const &color);
D2D1_COLOR_F d2d_color(Color const &color);

} // namespace composi::ui
