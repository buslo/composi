#pragma once

#include "text.hpp"
#include "visual.hpp"

#include "composi/layout/element.hpp"
#include "composi/ui/widgets.hpp"

#include <optional>
#include <string>

namespace composi::ui {

/// The element of Image(). It draws the file again for each new size, so a small photo and an SVG are both sharp.
/// One pixel of a photo is one point.
class ImageElement : public layout::Element, public Visual, public Described {
public:
    ImageElement();

    /// `file` can also be the source of an SVG. `color` replaces `currentColor` in an SVG.
    void set(std::string const &file,
             Fit fit,
             std::optional<Color> color);

    wuc::ContainerVisual visual() const override {
        return surface_.sprite();
    }
    void redraw() override;

    /// The image as an icon with this size in pixels, or null if there is none. The caller must destroy it.
    HICON make_icon(int pixels);

protected:
    Size pick_size(Proposal proposal) override;
    bool can_resize() const override {
        return true;
    }
    void placed(Motion motion) override;

private:
    void load();
    void paint_svg(ID2D1DeviceContext5 &context,
                   Size size) const;
    void paint_photo(ID2D1DeviceContext5 &context,
                     Size size);

    std::string file_;
    Fit fit_ = Fit::ScaleDown;
    std::optional<Color> color_;
    Size natural_;                    // zero if the file is missing or is not an image
    std::string svg_;                 // the source, or empty for a photo
    com_ptr<IWICBitmapSource> photo_; // with its pixels in memory
    com_ptr<ID2D1Bitmap1> bitmap_;    // the same on the graphics card
    unsigned bitmap_generation_ = 0;
    Size drawn_;
    double drawn_scale_ = 0; // 0 if the picture is old
    Surface surface_;
};

} // namespace composi::ui
