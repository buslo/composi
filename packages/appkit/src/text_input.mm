#include "text_input.hpp"

#include "drag_drop.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <utility>

namespace {

/// The space that an NSTextField puts at the left and at the right of its text.
constexpr double kFieldInset = 2;

/// Replaces the whole text as if the user did it, so that Undo, the cursor, and the font stay correct.
void replace_text(NSTextView *view,
                  NSString *text) {
    [view breakUndoCoalescing]; // Undo must not remove the text before this one too
    [view insertText:text replacementRange:NSMakeRange(0, view.string.length)];
    [view breakUndoCoalescing];
}

/// Gives the cursor the color of the text. The field must have the focus.
void color_cursor(NSTextField *field) {
    static_cast<NSTextView *>(field.currentEditor).insertionPointColor = field.textColor;
}

/// colorWithAlphaComponent: keeps the color of one appearance, so this asks again for each one.
NSColor *placeholder_color(NSColor *text) {
    return [NSColor colorWithName:nil
                  dynamicProvider:^NSColor *(NSAppearance *appearance) {
                      __block NSColor *color = nil;
                      [appearance performAsCurrentDrawingAppearance:^{
                          color = [text colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
                      }];
                      return [color colorWithAlphaComponent:color.alphaComponent * 0.45];
                  }];
}

} // namespace

@interface ComposiTextField : NSTextField
@end

@implementation ComposiTextField

- (BOOL)becomeFirstResponder {
    BOOL const accepted = [super becomeFirstResponder];
    color_cursor(self);
    return accepted;
}

@end

@interface ComposiSecureField : NSSecureTextField
@end

@implementation ComposiSecureField

- (BOOL)becomeFirstResponder {
    BOOL const accepted = [super becomeFirstResponder];
    color_cursor(self);
    return accepted;
}

@end

@interface ComposiFieldDelegate : NSObject <NSTextFieldDelegate>
@property(nonatomic) composi::ui::TextFieldElement *element; // null after the element is gone
@end

@implementation ComposiFieldDelegate

- (void)controlTextDidChange:(NSNotification *)notification {
    if (_element != nullptr) {
        _element->changed(static_cast<NSTextField *>(notification.object).stringValue);
    }
}

- (BOOL)control:(NSControl *)__unused control textView:(NSTextView *)__unused view doCommandBySelector:(SEL)command {
    return command == @selector(insertNewline:) && _element != nullptr && _element->submit();
}

@end

@interface ComposiTextView : ComposiDropTextView <NSTextViewDelegate>
@property(nonatomic) composi::ui::TextEditorElement *element; // null after the element is gone
@property(nonatomic, copy) NSString *placeholder;
@property(nonatomic, strong) NSUndoManager *history; // its own one, because the window shares one with all views
@end

@implementation ComposiTextView

- (void)drawRect:(NSRect)rect {
    [super drawRect:rect];
    if (self.string.length == 0) {
        [_placeholder drawInRect:self.bounds
                  withAttributes:@{
                      NSFontAttributeName : self.font,
                      NSForegroundColorAttributeName : placeholder_color(self.textColor),
                  }];
    }
}

- (NSUndoManager *)undoManagerForTextView:(NSTextView *)__unused view {
    return _history;
}

- (void)textDidChange:(NSNotification *)__unused notification {
    self.needsDisplay = YES; // for the placeholder
    if (_element != nullptr) {
        _element->changed(self.string);
    }
}

- (BOOL)textView:(NSTextView *)__unused view doCommandBySelector:(SEL)command {
    if (command != @selector(insertNewline:) || _element == nullptr) {
        return NO;
    }
    // Shift and Enter always make a new line.
    return (NSApp.currentEvent.modifierFlags & NSEventModifierFlagShift) == 0 && _element->submit();
}

- (NSString *)accessibilityPlaceholderValue {
    return _placeholder;
}

@end

@interface ComposiSelectableView : NSTextView
@end

@implementation ComposiSelectableView

/// Tab goes only to the inputs, as for a label of the system.
- (BOOL)canBecomeKeyView {
    return NO;
}

@end

namespace composi::ui {

void TextInputElement::set(State<std::string> const &state,
                           std::string const &text,
                           std::function<void()> on_submit) {
    bool const same = state_ && state_->cell() == state.cell();
    state_.emplace(state);
    on_submit_ = std::move(on_submit);
    show_if_new(text, same);
}

void TextInputElement::changed(NSString *text) {
    *state_ = std::string(text.UTF8String);
}

bool TextInputElement::submit() {
    if (!on_submit_) {
        return false;
    }
    std::function<void()> const action = on_submit_; // a copy, because the action can replace the original
    action();
    // The action often clears the text. If the last change is not committed yet, the State sees no difference and sends no update.
    show_if_new(state_->peek(), true);
    return true;
}

void TextInputElement::show_if_new(std::string const &text,
                                   bool undo) {
    NSString *string = native_string(text);
    // An equal text must not move the cursor.
    if (![string isEqualToString:shown()]) {
        show(string, undo);
    }
}

TextFieldElement::TextFieldElement(bool secure)
    : view_([secure ? [ComposiSecureField alloc] : [ComposiTextField alloc] initWithFrame:NSZeroRect]),
      delegate_([[ComposiFieldDelegate alloc] init]) {
    view_.wantsLayer = YES;
    view_.bordered = NO;
    view_.drawsBackground = NO;
    view_.focusRingType = NSFocusRingTypeNone;
    view_.usesSingleLineMode = YES;
    view_.cell.wraps = NO;
    view_.cell.scrollable = YES;
    view_.delegate = delegate_;
    delegate_.element = this;
}

TextFieldElement::~TextFieldElement() {
    delegate_.element = nullptr;
    detach(view_);
}

void TextFieldElement::set_style(std::string const &placeholder,
                                 TextStyle const &style,
                                 bool align_right) {
    view_.font = native_font(style);
    view_.textColor = native_color(style);
    view_.alignment = align_right ? NSTextAlignmentRight : NSTextAlignmentNatural;
    NSMutableParagraphStyle *paragraph = [[NSMutableParagraphStyle alloc] init];
    paragraph.alignment = view_.alignment;
    NSDictionary *attributes = @{
        NSFontAttributeName : view_.font,
        NSForegroundColorAttributeName : placeholder_color(view_.textColor),
        NSParagraphStyleAttributeName : paragraph,
    };
    view_.placeholderAttributedString = [[NSAttributedString alloc] initWithString:native_string(placeholder) attributes:attributes];
}

void TextFieldElement::set_enabled(bool enabled) {
    if (view_.enabled != enabled) {
        view_.enabled = enabled;
        view_.alphaValue = enabled ? 1 : 0.4;
    }
}

NSView *TextFieldElement::view() const {
    return view_;
}

/// The text must start at the same place as a Text.
void TextFieldElement::placed() {
    view_.frame = NSInsetRect(
       view_.frame,
       -kFieldInset,
       0);
}

Size TextFieldElement::pick_size(Proposal proposal) {
    return {proposal.width.value_or(160), std::ceil(view_.cell.cellSize.height)};
}

NSString *TextFieldElement::shown() const {
    return view_.stringValue;
}

void TextFieldElement::show(NSString *text,
                            bool undo) {
    auto *editor = static_cast<NSTextView *>(view_.currentEditor); // nil without the focus
    if (undo && editor != nil) {
        replace_text(editor, text);
    } else {
        view_.stringValue = text;
    }
}

TextEditorElement::TextEditorElement()
    : scroll_([[NSScrollView alloc] initWithFrame:NSZeroRect]),
      view_([ComposiTextView textViewUsingTextLayoutManager:NO]) {
    scroll_.wantsLayer = YES;
    scroll_.drawsBackground = NO;
    scroll_.hasVerticalScroller = YES;
    scroll_.autohidesScrollers = YES;
    scroll_.scrollerStyle = NSScrollerStyleOverlay;
    scroll_.horizontalScrollElasticity = NSScrollElasticityNone;
    scroll_.automaticallyAdjustsContentInsets = NO;
    scroll_.documentView = view_;

    view_.drawsBackground = NO;
    view_.focusRingType = NSFocusRingTypeNone;
    view_.richText = NO;
    view_.usesFontPanel = NO;
    view_.automaticQuoteSubstitutionEnabled = NO;
    view_.automaticDashSubstitutionEnabled = NO;
    view_.allowsUndo = YES;
    view_.history = [[NSUndoManager alloc] init];
    view_.textContainerInset = NSZeroSize;
    view_.textContainer.lineFragmentPadding = 0;
    view_.textContainer.widthTracksTextView = NO; // height_at() measures at other widths too
    view_.verticallyResizable = YES;
    view_.horizontallyResizable = NO;
    view_.maxSize = NSMakeSize(CGFLOAT_MAX, CGFLOAT_MAX);
    view_.delegate = view_;
    view_.element = this;
}

TextEditorElement::~TextEditorElement() {
    view_.element = nullptr;
    detach(scroll_);
}

void TextEditorElement::set_style(std::string const &placeholder,
                                  TextStyle const &style) {
    view_.placeholder = native_string(placeholder);
    view_.font = native_font(style);
    view_.textColor = native_color(style);
    view_.insertionPointColor = view_.textColor;
    view_.needsDisplay = YES;
}

NSView *TextEditorElement::focus_view() const {
    return view_.selectable ? view_ : nil;
}

void TextEditorElement::set_enabled(bool enabled) {
    if (view_.selectable != enabled) {
        view_.editable = enabled;
        view_.selectable = enabled;
        scroll_.alphaValue = enabled ? 1 : 0.4;
    }
}

void TextEditorElement::set_text_width(double width) const {
    if (view_.textContainer.size.width != width) {
        view_.textContainer.size = NSMakeSize(width, CGFLOAT_MAX);
    }
}

double TextEditorElement::height_at(double width) const {
    set_text_width(width);
    [view_.layoutManager ensureLayoutForTextContainer:view_.textContainer];
    double const line = [view_.layoutManager defaultLineHeightForFont:view_.font];
    double const text = std::max(
       line,
       NSHeight([view_.layoutManager usedRectForTextContainer:view_.textContainer]));
    return std::ceil(std::min(text,
                              line * *max_lines));
}

Size TextEditorElement::pick_size(Proposal proposal) {
    double const width = proposal.width.value_or(160);
    if (!max_lines) {
        return {width, proposal.height.value_or(80)};
    }
    // A stack asks for the sizes at no width and at all the width only to compare the widths.
    double const height = height_at(width > 0 && width != kInfinity ? width : CGFLOAT_MAX);
    return {width, height};
}

void TextEditorElement::placed() {
    NSSize const size = scroll_.contentSize;
    set_text_width(size.width);
    view_.minSize = size; // a click below the text goes to the text
    [view_.layoutManager ensureLayoutForTextContainer:view_.textContainer];
    double const text = std::ceil(NSHeight([view_.layoutManager usedRectForTextContainer:view_.textContainer]));
    [view_ setFrameSize:NSMakeSize(size.width, std::max(size.height, text))];
}

NSView *TextEditorElement::text_view() const {
    return view_;
}

NSString *TextEditorElement::shown() const {
    return view_.string;
}

void TextEditorElement::show(NSString *text,
                             bool undo) {
    if (undo) {
        replace_text(view_, text);
        return;
    }
    view_.string = text;
    [view_.history removeAllActions]; // the old text belongs to another State
    view_.needsDisplay = YES;
}

SelectableTextElement::SelectableTextElement()
    : view_([ComposiSelectableView textViewUsingTextLayoutManager:NO]) {
    view_.wantsLayer = YES;
    view_.drawsBackground = NO;
    view_.focusRingType = NSFocusRingTypeNone;
    view_.editable = NO;
    view_.richText = NO;
    view_.textContainerInset = NSZeroSize;
    view_.textContainer.lineFragmentPadding = 0;
    view_.textContainer.widthTracksTextView = NO; // pick_size() measures at other widths too
    view_.verticallyResizable = NO;
    view_.horizontallyResizable = NO;
}

SelectableTextElement::~SelectableTextElement() {
    detach(view_);
}

NSView *SelectableTextElement::view() const {
    return view_;
}

void SelectableTextElement::set(std::string const &text,
                                TextStyle const &style) {
    NSString *string = native_string(text);
    if (![string isEqualToString:view_.string]) { // an equal text must not clear the selection
        view_.string = string;
        sizes_.clear();
    }
    if (style_ != style) {
        style_ = style;
        view_.font = native_font(style);
        view_.textColor = native_color(style);
        sizes_.clear();
    }
}

Size SelectableTextElement::pick_size(Proposal proposal) {
    double const width = std::clamp(
       proposal.width.value_or(CGFLOAT_MAX),
       1.0,
       static_cast<double>(CGFLOAT_MAX));
    for (auto const &[known, size] : sizes_) {
        if (known == width) {
            return size;
        }
    }
    view_.textContainer.size = NSMakeSize(width, CGFLOAT_MAX);
    [view_.layoutManager ensureLayoutForTextContainer:view_.textContainer];
    NSSize const used = [view_.layoutManager usedRectForTextContainer:view_.textContainer].size;
    Size const size{std::ceil(used.width), std::ceil(used.height)};
    if (sizes_.size() == 8) { // a resize of the window gives a new width each time
        sizes_.erase(sizes_.begin());
    }
    sizes_.emplace_back(width, size);
    return size;
}

void SelectableTextElement::placed() {
    // The view can be a part of a pixel narrower than the frame, and then the last word would wrap.
    if (view_.textContainer.size.width != frame().size.width) {
        view_.textContainer.size = NSMakeSize(frame().size.width, CGFLOAT_MAX);
    }
}

} // namespace composi::ui
