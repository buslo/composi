#pragma once

#include "visual.hpp"

#include "compose/appkit/widgets.hpp"
#include "compose/layout/element.hpp"

#include <string>

namespace compose::appkit {

/// The element of Image(). The layer scales the picture, so a new size does not draw it again.
class ImageElement : public layout::Element, public Visual {
public:
    ImageElement();
    ~ImageElement() override;

    void set(std::string const &file, Fit fit);

    CALayer *layer() const override { return layer_; }
    void placed() override;

protected:
    Size pick_size(Proposal proposal) override;

private:
    std::string file_;
    Fit fit_ = Fit::ScaleDown;
    NSImage *image_ = nil; // nil if the file is missing or is not an image
    double scale_ = 0;     // the scale of the layer contents, or 0 if the image is new
    CALayer *layer_ = [CALayer layer];
};

} // namespace compose::appkit
