#include "text.hpp"

#import <CoreText/CoreText.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace {

/// The place where a text with a limit of lines ends.
struct Cut {
    CFIndex start = 0; // the first character of the last line
    CFIndex end = 0;   // the first character after the last line
    bool cut = false;  // some text comes after the last line
};

Cut find_cut(CTFramesetterRef framesetter,
             CFIndex length,
             int max_lines,
             double width) {
    if (max_lines == composi::ui::kUnlimited) {
        return {
            0,
            length,
            false,
        };
    }
    CTTypesetterRef typesetter = CTFramesetterGetTypesetter(framesetter);
    Cut cut;
    for (int line = 0; line < std::max(1, max_lines) && cut.end < length; ++line) {
        cut.start = cut.end;
        cut.end += std::max<CFIndex>(1, CTTypesetterSuggestLineBreak(
                                           typesetter,
                                           cut.start,
                                           width));
    }
    cut.cut = cut.end < length;
    return cut;
}

/// The last line with "…" at its end, or null if not even that fits. The caller releases it.
CTLineRef create_last_line(NSAttributedString *text,
                           Cut const &cut,
                           double width) {
    NSUInteger const start = static_cast<NSUInteger>(cut.start);
    NSDictionary *style = [text attributesAtIndex:start effectiveRange:nullptr];
    NSAttributedString *dots = [[NSAttributedString alloc] initWithString:@"…" attributes:style];

    // The rest of the paragraph. If it fits, the dots stand for the next paragraph.
    NSRange const rest = NSMakeRange(start, text.length - start);
    NSRange const newline = [text.string rangeOfCharacterFromSet:NSCharacterSet.newlineCharacterSet options:0 range:rest];
    NSMutableAttributedString *line = [[text attributedSubstringFromRange:newline.location == NSNotFound ? rest : NSMakeRange(start, newline.location - start)] mutableCopy];
    if (newline.location != NSNotFound) {
        [line appendAttributedString:dots];
    }
    CTLineRef whole = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef) line);
    CTLineRef token = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef) dots);
    CTLineRef result = CTLineCreateTruncatedLine(
       whole,
       width,
       kCTLineTruncationEnd,
       token);
    CFRelease(token);
    CFRelease(whole);
    return result;
}

} // namespace

/// Draws one text. The layer below a flipped view has its origin at the top, and Core Text needs it at the bottom.
@interface ComposiTextLayer : CALayer
@property(nonatomic) CTFramesetterRef framesetter;
@property(nonatomic, strong) NSAttributedString *text;
@property(nonatomic) int maxLines;
@property(nonatomic, strong) NSColor *color;
@end

@implementation ComposiTextLayer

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
        CGContextTranslateCTM(
           context,
           0,
           bounds.size.height);
        CGContextScaleCTM(
           context,
           1,
           -1);
    }
    CGContextSetTextMatrix(context, CGAffineTransformIdentity);
    [NSApp.effectiveAppearance performAsCurrentDrawingAppearance:^{
        CGContextSetFillColorWithColor(context, self.color.CGColor);
    }];
    CGPathRef path = CGPathCreateWithRect(bounds, nullptr);
    CTFrameRef frame = CTFramesetterCreateFrame(
       _framesetter,
       CFRangeMake(0, 0),
       path,
       nullptr);
    NSArray *lines = (__bridge NSArray *) CTFrameGetLines(frame);
    Cut const cut = find_cut(
       _framesetter,
       static_cast<CFIndex>(_text.length),
       _maxLines,
       bounds.size.width);
    if (!cut.cut || lines.count < static_cast<NSUInteger>(_maxLines)) {
        CTFrameDraw(frame, context);
    } else {
        for (int i = 0; i < _maxLines; ++i) {
            CGPoint origin;
            CTFrameGetLineOrigins(
               frame,
               CFRangeMake(i, 1),
               &origin);
            CGContextSetTextPosition(
               context,
               origin.x,
               origin.y);
            if (i + 1 < _maxLines) {
                CTLineDraw((__bridge CTLineRef) lines[static_cast<NSUInteger>(i)], context);
            } else if (CTLineRef last = create_last_line(
                          _text,
                          cut,
                          bounds.size.width)) {
                CTLineDraw(last, context);
                CFRelease(last);
            }
        }
    }
    CFRelease(frame);
    CGPathRelease(path);
}

@end

namespace composi::ui {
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

NSFont *native_font(TextStyle const &style) {
    return [NSFont systemFontOfSize:style.size weight:native(style.weight)];
}

NSColor *native_color(TextStyle const &style) {
    return style.color ? [NSColor colorWithSRGBRed:style.color->red green:style.color->green blue:style.color->blue alpha:style.color->alpha] : NSColor.labelColor;
}

NSString *native_string(std::string const &text) {
    NSString *string = [[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSUTF8StringEncoding];
    return string != nil ? string : @"";
}

TextElement::TextElement()
    : layer_([ComposiTextLayer layer]) {
    layer_.needsDisplayOnBoundsChange = YES;
}
TextElement::~TextElement() {
    detach(layer_);
}

CALayer *TextElement::layer() const {
    return layer_;
}
void TextElement::appearance_changed() {
    [layer_ setNeedsDisplay];
}

void TextElement::set(std::string const &text,
                      TextStyle const &style,
                      int max_lines) {
    max_lines = std::max(1, max_lines);
    if (style_ == style && text_ == text && max_lines_ == max_lines) {
        return;
    }
    text_ = text;
    style_ = style;
    max_lines_ = max_lines;
    NSDictionary *attributes = @{
        (__bridge NSString *) kCTFontAttributeName : native_font(style),
        (__bridge NSString *) kCTForegroundColorFromContextAttributeName : @YES,
    };
    NSAttributedString *attributed = [[NSAttributedString alloc] initWithString:native_string(text) attributes:attributes];
    CTFramesetterRef framesetter = CTFramesetterCreateWithAttributedString((__bridge CFAttributedStringRef) attributed);
    layer_.framesetter = framesetter;
    layer_.text = attributed;
    layer_.maxLines = max_lines;
    ideal_.reset();
    smallest_.reset();
    last_.reset();
    CFRelease(framesetter);
    layer_.color = native_color(style);
    [layer_ setNeedsDisplay];
}

Size TextElement::size_at(double width) const {
    Cut const cut = find_cut(
       layer_.framesetter,
       static_cast<CFIndex>(layer_.text.length),
       max_lines_,
       width);
    CGSize size = CTFramesetterSuggestFrameSizeWithConstraints(
       layer_.framesetter,
       CFRangeMake(0, cut.end),
       nullptr,
       CGSizeMake(width, CGFLOAT_MAX),
       nullptr);
    if (cut.cut) {
        // The dots change the width of the last line.
        if (CTLineRef last = create_last_line(
               layer_.text,
               cut,
               width)) {
            size.width = std::max(
               size.width,
               CTLineGetTypographicBounds(
                  last,
                  nullptr,
                  nullptr,
                  nullptr));
            CFRelease(last);
        }
        size.width = std::min(size.width, width);
    }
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

} // namespace composi::ui
