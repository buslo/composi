#pragma once

#include "accessibility.hpp"
#include "visual.hpp"

#include "composi/layout/element.hpp"
#include "composi/ui/widgets.hpp"

#include <optional>
#include <string>

namespace composi::ui {

/// The path of an image file. A relative one starts in the resource folder.
NSString *image_path(std::string const &file);

/// The element of Image(). The layer scales a bitmap. A vector image, such as an SVG, draws again for each new size.
class ImageElement : public layout::Element, public Visual, public LayerAccessibility {
public:
    ImageElement();
    ~ImageElement() override;

    /// `file` can also be the source of an SVG. `color` replaces `currentColor` in an SVG.
    void set(std::string const &file,
             Fit fit,
             std::optional<Color> color);

    CALayer *layer() const override {
        return layer_;
    }
    NSAccessibilityRole native_role() const override {
        return NSAccessibilityImageRole;
    }
    bool can_resize() const override {
        return true;
    }
    void placed() override;
    void appearance_changed() override;

protected:
    Size pick_size(Proposal proposal) override;

private:
    void load(NSString *path);
    void load_svg(NSString *source);
    void show(NSImage *image);
    void paint_svg();

    std::string file_;
    Fit fit_ = Fit::ScaleDown;
    NSImage *image_ = nil; // nil if the file is missing or is not an image
    NSString *svg_ = nil;  // the source of an SVG with `currentColor`
    std::optional<Color> color_;
    Size natural_;
    bool is_vector_ = false;
    double scale_ = 0; // the scale of the layer contents, or 0 if the image is new
    Size drawn_;       // the size of the layer contents of a vector image
    CALayer *layer_ = [CALayer layer];
};

} // namespace composi::ui
