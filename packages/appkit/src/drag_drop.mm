#include "drag_drop.hpp"

#include "clipboard.hpp"
#include "file_url.hpp"
#include "text.hpp"

#include "composi/ui/platform/locals.hpp"

#include <any>
#include <cmath>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <typeinfo>
#include <utility>

namespace composi::ui {
namespace {

/// The mark on the pasteboard for a value that stays in this app.
NSPasteboardType const kValueType = @"dev.composi.value";

/// The distance that the pointer moves before a press becomes a drag.
constexpr double kDragDistance = 4;

/// The press that can become a drag. All sources share it, because a source can be inside another one.
struct Press {
    NSInteger number = -1;
    NSPoint start = NSZeroPoint;
};
Press g_press;

/// Puts the layers into their paint order, because renderInContext: ignores zPosition.
void sort_layers(CALayer *layer) {
    NSArray<CALayer *> *sorted = [layer.sublayers sortedArrayWithOptions:NSSortStable
                                                         usingComparator:^NSComparisonResult(CALayer *a,
                                                                                             CALayer *b) {
                                                             return a.zPosition < b.zPosition ? NSOrderedAscending : a.zPosition > b.zPosition ? NSOrderedDescending
                                                                                                                                               : NSOrderedSame;
                                                         }];
    if (sorted != nil && ![sorted isEqualToArray:layer.sublayers]) {
        layer.sublayers = sorted;
    }
    for (CALayer *child in sorted) {
        sort_layers(child);
    }
}

NSImage *picture_of(NSView *view) {
    NSSize const size = view.bounds.size;
    double const scale = view.window.backingScaleFactor;
    auto const pixels = [=](double length) {
        return static_cast<NSInteger>(std::ceil(length * scale));
    };
    NSBitmapImageRep *bitmap = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:pixels(size.width) pixelsHigh:pixels(size.height) bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
    bitmap.size = size;
    NSImage *image = [[NSImage alloc] initWithSize:size];
    NSGraphicsContext *context = [NSGraphicsContext graphicsContextWithBitmapImageRep:bitmap];
    if (context == nil) {
        return image; // an empty element
    }
    [CATransaction begin];
    CATransaction.disableActions = YES;
    sort_layers(view.layer);
    [CATransaction commit];
    CGContextTranslateCTM(
       context.CGContext,
       0,
       size.height); // the y of the bitmap goes up
    CGContextScaleCTM(
       context.CGContext,
       1,
       -1);
    [view.layer renderInContext:context.CGContext];
    [image addRepresentation:bitmap];
    return image;
}

} // namespace
} // namespace composi::ui

@interface ComposiDraggableView : NSView <NSDraggingSource>
@property(nonatomic) composi::ui::DraggableElement *element; // null after the element is gone
@end

@implementation ComposiDraggableView

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    self.wantsLayer = YES;
    return self;
}

- (BOOL)isFlipped {
    return YES;
}

- (BOOL)mouseDownCanMoveWindow {
    return NO;
}

/// The press itself can go to a button inside, so the drag starts to count at its first move.
- (void)mouseDragged:(NSEvent *)event {
    composi::ui::Press &press = composi::ui::g_press;
    if (event.eventNumber != press.number) {
        press = {event.eventNumber, event.locationInWindow};
        composi::ui::DragSession::end(); // a new press means that the old drag is over, also if AppKit did not say it
    }
    double const distance = std::hypot(
       event.locationInWindow.x - press.start.x,
       event.locationInWindow.y - press.start.y);
    if (_element != nullptr && _element->enabled && !composi::ui::DragSession::is_active() && distance >= composi::ui::kDragDistance) {
        [self startWithEvent:event];
    }
    [super mouseDragged:event]; // an OnClick around this view must see that the press is over
}

- (void)startWithEvent:(NSEvent *)event {
    NSMutableArray<NSDraggingItem *> *items = [NSMutableArray array];
    for (id<NSPasteboardWriting> writer in composi::ui::drag_items(_element->value)) {
        NSDraggingItem *item = [[NSDraggingItem alloc] initWithPasteboardWriter:writer];
        // One picture stands for all the files.
        [item setDraggingFrame:self.bounds contents:items.count == 0 ? composi::ui::picture_of(self) : nil];
        [items addObject:item];
    }
    if (items.count == 0) {
        return;
    }
    composi::ui::DragSession::begin(_element->value);
    [self beginDraggingSessionWithItems:items event:event source:self];
}

- (NSDragOperation)draggingSession:(NSDraggingSession *)__unused session sourceOperationMaskForDraggingContext:(NSDraggingContext)context {
    return context == NSDraggingContextWithinApplication ? NSDragOperationMove | NSDragOperationCopy : NSDragOperationCopy;
}

- (void)draggingSession:(NSDraggingSession *)__unused session endedAtPoint:(NSPoint)__unused point operation:(NSDragOperation)__unused operation {
    composi::ui::DragSession::end();
}

@end

@interface ComposiDropView : NSView
@property(nonatomic) composi::ui::DropElement *element; // null after the element is gone
@end

@implementation ComposiDropView

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    self.wantsLayer = YES;
    [self registerForDraggedTypes:@[ composi::ui::kValueType, NSPasteboardTypeFileURL, NSPasteboardTypeString ]];
    return self;
}

- (BOOL)isFlipped {
    return YES;
}

- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
    return composi::ui::DropElement::enter(self, sender);
}

- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)sender {
    return composi::ui::DropElement::enter(self, sender);
}

- (void)draggingExited:(id<NSDraggingInfo>)__unused sender {
    composi::ui::DropElement::leave();
}

- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    return composi::ui::DropElement::drop(self, sender);
}

@end

@implementation ComposiDropTextView {
    BOOL _forwards; // the drop goes to a DropTarget
}

/// The standard editor does not know a DropTarget around its field. A password keeps its own editor.
+ (NSTextView *)editorFor:(id)client in:(ComposiDropTextView *__strong *)editor {
    if (![client isKindOfClass:NSTextField.class] || [client isKindOfClass:NSSecureTextField.class]) {
        return nil;
    }
    if (*editor == nil) {
        *editor = [[ComposiDropTextView alloc] initWithFrame:NSZeroRect];
        (*editor).fieldEditor = YES;
        for (NSNotificationName name in @[ NSUndoManagerDidUndoChangeNotification, NSUndoManagerDidRedoChangeNotification ]) {
            [NSNotificationCenter.defaultCenter addObserver:*editor selector:@selector(textUndone:) name:name object:nil];
        }
    }
    return *editor;
}

/// AppKit does not report an undo in a text field, so the State would keep the old text.
- (void)textUndone:(NSNotification *)notification {
    if (self.undoManager != nil && notification.object == self.undoManager) {
        [self didChangeText];
    }
}

- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
    NSDragOperation const operation = composi::ui::DropElement::enter(
       self,
       sender,
       true);
    _forwards = operation != NSDragOperationNone;
    return _forwards ? operation : [super draggingEntered:sender];
}

- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)sender {
    return _forwards ? composi::ui::DropElement::enter(self, sender, true) : [super draggingUpdated:sender];
}

- (void)draggingExited:(id<NSDraggingInfo>)sender {
    if (_forwards) {
        composi::ui::DropElement::leave();
        return;
    }
    [super draggingExited:sender];
}

- (BOOL)prepareForDragOperation:(id<NSDraggingInfo>)sender {
    return _forwards || [super prepareForDragOperation:sender];
}

- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    return _forwards ? composi::ui::DropElement::drop(self, sender, true) : [super performDragOperation:sender];
}

- (void)concludeDragOperation:(id<NSDraggingInfo>)sender {
    if (!_forwards) {
        [super concludeDragOperation:sender];
    }
}

@end

namespace composi::ui {
namespace {

std::any &dragged() {
    static std::any value;
    return value;
}

/// The value of a drag as `type`, or nothing. Another app can only give files or a text.
std::any value_of(id<NSDraggingInfo> info,
                  std::type_info const &type) {
    if (DragSession::is_active()) {
        return dragged().type() == type ? dragged() : std::any{};
    }
    NSPasteboard *board = info.draggingPasteboard;
    if (type != typeid(Files) && type != typeid(std::string)) {
        return {};
    }
    Files files{read_files(board)};
    if (type == typeid(Files)) {
        return files.paths.empty() ? std::any{} : std::any(std::move(files));
    }
    auto text = files.paths.empty() ? read_text(board) : std::nullopt; // the Finder adds the name of a file as a text
    return text ? std::any(*std::move(text)) : std::any{};
}

struct Target {
    DropElement *element = nullptr;
    std::any value;
};

Target find_target(NSView *view,
                   id<NSDraggingInfo> info,
                   bool keeps_text) {
    for (; view != nil; view = view.superview) {
        DropElement *element = [view isKindOfClass:ComposiDropView.class] ? static_cast<ComposiDropView *>(view).element : nullptr;
        if (element == nullptr || !element->enabled || (keeps_text && *element->type == typeid(std::string))) {
            continue;
        }
        if (std::any value = value_of(info, *element->type); value.has_value()) {
            return {element, std::move(value)};
        }
    }
    return {};
}

/// The target below the pointer. Its function stays valid after the element is gone, so that no State stays true.
struct Entered {
    DropElement const *element = nullptr;
    std::function<void(bool)> over;
};
Entered &entered() {
    static Entered current;
    return current;
}

void set_entered(DropElement const *element) {
    if (entered().element == element) {
        return;
    }
    Entered const old = std::exchange(
       entered(),
       element != nullptr ? Entered{element, element->over} : Entered{});
    if (old.over) {
        old.over(false);
    }
    if (element != nullptr && element->over) {
        element->over(true);
    }
}

} // namespace

void DragSession::begin(std::any value) {
    dragged() = std::move(value);
}
void DragSession::end() {
    dragged().reset();
    DropElement::leave();
}
bool DragSession::is_active() {
    return dragged().has_value();
}

NSArray<id<NSPasteboardWriting>> *drag_items(std::any const &value) {
    NSMutableArray<id<NSPasteboardWriting>> *items = [NSMutableArray array];
    if (auto const *files = std::any_cast<Files>(&value)) {
        for (std::filesystem::path const &path : files->paths) {
            [items addObject:file_url(path)];
        }
        return items;
    }
    NSPasteboardItem *item = [[NSPasteboardItem alloc] init];
    if (auto const *text = std::any_cast<std::string>(&value)) {
        [item setString:native_string(*text) forType:NSPasteboardTypeString];
    } else {
        [item setString:@"" forType:kValueType];
    }
    [items addObject:item];
    return items;
}

DraggableElement::DraggableElement()
    : view_([[ComposiDraggableView alloc] initWithFrame:NSZeroRect]) {
    view_.element = this;
}

DraggableElement::~DraggableElement() {
    view_.element = nullptr;
    detach(view_);
}

NSView *DraggableElement::view() const {
    return view_;
}
CALayer *DraggableElement::layer() const {
    return view_.layer;
}

DropElement::DropElement()
    : view_([[ComposiDropView alloc] initWithFrame:NSZeroRect]) {
    view_.element = this;
}

DropElement::~DropElement() {
    view_.element = nullptr;
    if (entered().element == this) {
        entered().element = nullptr; // leave() still writes the State
    }
    detach(view_);
}

NSView *DropElement::view() const {
    return view_;
}
CALayer *DropElement::layer() const {
    return view_.layer;
}

NSDragOperation DropElement::enter(NSView *view,
                                   id<NSDraggingInfo> info,
                                   bool keeps_text) {
    Target const target = find_target(
       view,
       info,
       keeps_text);
    set_entered(target.element);
    if (target.element == nullptr) {
        return NSDragOperationNone;
    }
    // A native text view deletes its text after a move, so only our own source gets one.
    return DragSession::is_active() ? NSDragOperationMove : NSDragOperationCopy;
}

void DropElement::leave() {
    Entered const old = std::exchange(entered(), {});
    if (old.over) {
        old.over(false);
    }
}

bool DropElement::drop(NSView *view,
                       id<NSDraggingInfo> info,
                       bool keeps_text) {
    Target const target = find_target(
       view,
       info,
       keeps_text);
    leave();
    if (target.element == nullptr) {
        return false;
    }
    auto const run = target.element->action; // a copy, because the action can replace the original
    run(target.value);
    return true;
}

namespace {

struct DraggableNode : layout::WrapperNode {
    std::any value;
    DraggableNode(NodePtr node,
                  std::any v)
        : WrapperNode(std::move(node)),
          value(std::move(v)) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<DraggableElement>();
    }
    void update(layout::Element &element) const override {
        auto &draggable = static_cast<DraggableElement &>(element);
        draggable.value = value;
        draggable.enabled = !is_disabled.current();
    }
};

struct DropNode : layout::WrapperNode {
    std::type_info const *type;
    std::function<void(std::any const &)> action;
    std::function<void(bool)> over;
    DropNode(NodePtr node,
             std::type_info const &t,
             std::function<void(std::any const &)> a,
             std::function<void(bool)> o)
        : WrapperNode(std::move(node)),
          type(&t),
          action(std::move(a)),
          over(std::move(o)) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<DropElement>();
    }
    void update(layout::Element &element) const override {
        auto &target = static_cast<DropElement &>(element);
        target.type = type;
        target.action = action;
        target.over = over;
        target.enabled = !is_disabled.current();
    }
};

} // namespace

Chain operator|(Chain chain,
                Draggable draggable) {
    return Chain{std::make_shared<DraggableNode>(
       std::move(chain).release(),
       std::move(draggable.value))};
}

Chain detail::drop_target(Chain chain,
                          std::type_info const &type,
                          std::function<void(std::any const &)> action,
                          std::function<void(bool)> over) {
    return Chain{std::make_shared<DropNode>(
       std::move(chain).release(),
       type,
       std::move(action),
       std::move(over))};
}

} // namespace composi::ui
