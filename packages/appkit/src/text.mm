#include "text.hpp"

#import <CoreText/CoreText.h>

#include <algorithm>
#include <cmath>
#include <string>

/// Draws one text. The layer below a flipped view has its origin at the top, and Core Text needs it at the bottom.
@interface ComposeTextLayer : CALayer
@property(nonatomic) CTFramesetterRef framesetter;
@property(nonatomic, strong) NSColor *color;
@end

@implementation ComposeTextLayer

/// No animation. The layer draws after the update, and the default one fades the old text and stretches it to the new size.
- (id<CAAction>)actionForKey:(NSString *)__unused key {
    return nil;
}

- (void)dealloc {
    if (_framesetter != nullptr) {
        CFRelease(_framesetter);
    }
}

- (void)setFramesetter:(CTFramesetterRef)framesetter {
    if (framesetter != nullptr) {
        CFRetain(framesetter);
    }
    if (_framesetter != nullptr) {
        CFRelease(_framesetter);
    }
    _framesetter = framesetter;
}

- (void)drawInContext:(CGContextRef)context {
    if (_framesetter == nullptr) {
        return;
    }
    CGRect const bounds = self.bounds;
    if (CGContextGetCTM(context).d < 0) {
        CGContextTranslateCTM(context, 0, bounds.size.height);
        CGContextScaleCTM(context, 1, -1);
    }
    CGContextSetTextMatrix(context, CGAffineTransformIdentity);
    [NSApp.effectiveAppearance performAsCurrentDrawingAppearance:^{
        CGContextSetFillColorWithColor(context, self.color.CGColor);
    }];
    CGPathRef path = CGPathCreateWithRect(bounds, nullptr);
    CTFrameRef frame = CTFramesetterCreateFrame(_framesetter, CFRangeMake(0, 0), path, nullptr);
    CTFrameDraw(frame, context);
    CFRelease(frame);
    CGPathRelease(path);
}

@end

namespace compose::appkit {
namespace {

NSFontWeight native(Weight weight) {
    switch (weight) {
    case Weight::Regular:
        return NSFontWeightRegular;
    case Weight::Medium:
        return NSFontWeightMedium;
    case Weight::Semibold:
        return NSFontWeightSemibold;
    case Weight::Bold:
        return NSFontWeightBold;
    }
    return NSFontWeightRegular;
}

} // namespace

NSFont *native_font(TextStyle const &style) { return [NSFont systemFontOfSize:style.size weight:native(style.weight)]; }

NSColor *native_color(TextStyle const &style) {
    return style.color ? [NSColor colorWithSRGBRed:style.color->red green:style.color->green blue:style.color->blue alpha:style.color->alpha] : NSColor.labelColor;
}

NSString *native_string(std::string const &text) {
    NSString *string = [[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSUTF8StringEncoding];
    return string != nil ? string : @"";
}

TextElement::TextElement() : layer_([ComposeTextLayer layer]) { layer_.needsDisplayOnBoundsChange = YES; }
TextElement::~TextElement() { [layer_ removeFromSuperlayer]; }

CALayer *TextElement::layer() const { return layer_; }
void TextElement::appearance_changed() { [layer_ setNeedsDisplay]; }

void TextElement::set(std::string const &text, TextStyle const &style) {
    if (style_ == style && text_ == text) {
        return;
    }
    text_ = text;
    style_ = style;
    NSDictionary *attributes = @{
        (__bridge NSString *) kCTFontAttributeName : native_font(style),
        (__bridge NSString *) kCTForegroundColorFromContextAttributeName : @YES,
    };
    NSAttributedString *attributed = [[NSAttributedString alloc] initWithString:native_string(text) attributes:attributes];
    CTFramesetterRef framesetter = CTFramesetterCreateWithAttributedString((__bridge CFAttributedStringRef) attributed);
    layer_.framesetter = framesetter;
    ideal_.reset();
    smallest_.reset();
    last_.reset();
    CFRelease(framesetter);
    layer_.color = native_color(style);
    [layer_ setNeedsDisplay];
}

Size TextElement::size_at(double width) const {
    CGSize const size = CTFramesetterSuggestFrameSizeWithConstraints(layer_.framesetter, CFRangeMake(0, 0), nullptr, CGSizeMake(width, CGFLOAT_MAX), nullptr);
    return {std::ceil(size.width), std::ceil(size.height)};
}

Size TextElement::pick_size(Proposal proposal) {
    if (!ideal_) {
        ideal_ = size_at(CGFLOAT_MAX);
    }
    if (!proposal.width || *proposal.width >= ideal_->width) {
        return *ideal_;
    }
    // Core Text reads a width of zero as "no limit", so the smallest offer is one point.
    double const width = std::max(1.0, *proposal.width);
    std::optional<Measured> &known = width == 1 ? smallest_ : last_;
    if (!known || known->width != width) {
        known = {width, size_at(width)};
    }
    return known->size;
}

} // namespace compose::appkit
