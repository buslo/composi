#include "image.hpp"

#include <algorithm>
#include <string>

namespace compose::appkit {

ImageElement::ImageElement() {
    layer_.masksToBounds = YES;                     // for Fit::Cover
    layer_.minificationFilter = kCAFilterTrilinear; // a large photo stays smooth at a small size
}

ImageElement::~ImageElement() { [layer_ removeFromSuperlayer]; }

void ImageElement::set(std::string const &file, Fit fit) {
    fit_ = fit;
    if (file == file_) {
        return;
    }
    file_ = file;
    scale_ = 0;
    NSString *path = @(file.c_str());
    if (!path.absolutePath) {
        path = [NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:path];
    }
    image_ = [[NSImage alloc] initWithContentsOfFile:path];
    if (image_ == nil) {
        NSLog(@"compose: no image at %@", path);
    }
}

void ImageElement::placed() {
    layer_.contentsGravity = fit_ == Fit::Cover ? kCAGravityResizeAspectFill : kCAGravityResize;
    if (scale_ != layer_.contentsScale) {
        scale_ = layer_.contentsScale;
        layer_.contents = [image_ layerContentsForContentsScale:scale_];
    }
}

Size ImageElement::pick_size(Proposal proposal) {
    Size const natural{image_.size.width, image_.size.height};
    if (natural.width <= 0 || natural.height <= 0) {
        return {};
    }
    if (!proposal.width && !proposal.height) {
        return natural;
    }
    // The scale at which the whole image fits.
    double scale = std::min(proposal.width.value_or(kInfinity) / natural.width, proposal.height.value_or(kInfinity) / natural.height);
    if (fit_ == Fit::ScaleDown) {
        scale = std::min(scale, 1.0);
    }
    Size const whole{natural.width * scale, natural.height * scale};
    if (fit_ == Fit::ScaleDown || fit_ == Fit::Contain) {
        return whole;
    }
    return {proposal.width.value_or(whole.width), proposal.height.value_or(whole.height)};
}

} // namespace compose::appkit
