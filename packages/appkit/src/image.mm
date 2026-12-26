#include "image.hpp"

#include "text.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>

namespace composi::ui {

NSString *image_path(std::string const &file) {
    NSString *path = @(file.c_str());
    return path.absolutePath ? path : [NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:path];
}

ImageElement::ImageElement() {
    layer_.masksToBounds = YES;                     // for Fit::Cover
    layer_.minificationFilter = kCAFilterTrilinear; // a large photo stays smooth at a small size
}

ImageElement::~ImageElement() {
    detach(layer_);
}

void ImageElement::set(std::string const &file,
                       Fit fit,
                       std::optional<Color> color) {
    fit_ = fit;
    bool const new_color = color != color_;
    color_ = color;
    if (file != file_) {
        file_ = file;
        if (file.starts_with("<svg")) {
            load_svg(native_string(file));
            return;
        }
        load(image_path(file));
    } else if (new_color) {
        paint_svg();
    }
}

void ImageElement::load_svg(NSString *source) {
    svg_ = [source containsString:@"currentColor"] ? source : nil;
    layer_.opacity = 1;
    show([[NSImage alloc] initWithData:[source dataUsingEncoding:NSUTF8StringEncoding]]);
}

void ImageElement::load(NSString *path) {
    svg_ = nil;
    layer_.opacity = 1;
    if ([path.pathExtension.lowercaseString isEqualToString:@"svg"]) {
        NSString *source = [NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:nil];
        svg_ = [source containsString:@"currentColor"] ? source : nil;
    }
    NSImage *image = [[NSImage alloc] initWithContentsOfFile:path];
    if (image == nil) {
        NSLog(@"composi: no image at %@", path);
    }
    show(image);
}

void ImageElement::show(NSImage *image) {
    image_ = image;
    scale_ = 0;
    natural_ = {image_.size.width, image_.size.height};
    is_vector_ = image_.representations.firstObject.pixelsWide == 0; // it has no pixels of its own
    paint_svg();
}

/// AppKit paints `currentColor` in black, so the source gets the real color.
void ImageElement::paint_svg() {
    if (svg_ == nil) {
        return;
    }
    __block NSColor *color = nil;
    [NSApp.effectiveAppearance performAsCurrentDrawingAppearance:^{
        color = [native_color({.color = color_}) colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
    }];
    auto const byte = [](double value) {
        return static_cast<int>(std::lround(std::clamp(value, 0.0, 1.0) * 255));
    };
    NSString *hex = [NSString stringWithFormat:@"#%02x%02x%02x", byte(color.redComponent), byte(color.greenComponent), byte(color.blueComponent)];
    NSString *source = [svg_ stringByReplacingOccurrencesOfString:@"currentColor" withString:hex];
    image_ = [[NSImage alloc] initWithData:[source dataUsingEncoding:NSUTF8StringEncoding]];
    layer_.opacity = static_cast<float>(color.alphaComponent); // for the whole image, so that lines that cross stay even
    scale_ = 0;
}

void ImageElement::appearance_changed() {
    if (!color_ && svg_ != nil) {
        paint_svg();
        placed();
    }
}

void ImageElement::placed() {
    layer_.contentsGravity = fit_ == Fit::Cover ? kCAGravityResizeAspectFill : kCAGravityResize;
    Size size{layer_.bounds.size.width, layer_.bounds.size.height};
    if (size.width <= 0 || size.height <= 0) {
        return;
    }
    if (fit_ == Fit::Cover) {
        double const scale = std::max(size.width / natural_.width, size.height / natural_.height);
        size = {natural_.width * scale, natural_.height * scale};
    }
    if (scale_ == layer_.contentsScale && (!is_vector_ || size == drawn_)) {
        return;
    }
    scale_ = layer_.contentsScale;
    if (is_vector_) {
        drawn_ = size;
        image_.size = NSMakeSize(size.width, size.height);
    }
    layer_.contents = [image_ layerContentsForContentsScale:scale_];
}

Size ImageElement::pick_size(Proposal proposal) {
    Size const natural = natural_;
    if (natural.width <= 0 || natural.height <= 0) {
        return {};
    }
    if (!proposal.width && !proposal.height) {
        return natural;
    }
    // The scale at which the whole image fits.
    double scale = std::min(
       proposal.width.value_or(kInfinity) / natural.width,
       proposal.height.value_or(kInfinity) / natural.height);
    if (fit_ == Fit::ScaleDown) {
        scale = std::min(scale, 1.0);
    }
    Size const whole{natural.width * scale, natural.height * scale};
    if (fit_ == Fit::ScaleDown || fit_ == Fit::Contain) {
        return whole;
    }
    return {proposal.width.value_or(whole.width), proposal.height.value_or(whole.height)};
}

} // namespace composi::ui
