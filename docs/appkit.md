# The appkit package

This document gives the reasons behind the code in `packages/appkit`. It draws the widgets that [the ui package](ui.md) declares, so the headers are there.

## Windows

A `Window` is a node, so the state decides which windows are open and what their titles are:

```cpp
run([] {
    State help{false};
    Window({.title = "Counter"}, [=] { counter(help); });
    if (*help) {
        Window({.title = "Help", .on_close = [=] { help = false; }}, [] { Text("..."); });
    }
});
```

The close button calls `on_close` and does not close the window, because the state must stay correct. The window goes away when the app no longer declares it.
Without `on_close`, the window closes immediately. `run()` returns after the last window closes, but not while there is a `SystemTray`, and each effect gets its cleanup.

`min_width`, `min_height`, `max_width`, and `max_height` limit the size of the content. The title bar is not part of that size.
AppKit applies the limits only when the user changes the size. `WindowElement` applies them to `width` and `height`, and to the current size when a limit changes.

`.title_bar = false` hides the bar and the title. The content then starts at the top edge, below the three window buttons, so keep the top left corner free.
The title still names the window for Mission Control and VoiceOver.

A `WindowDragBox` replaces the title bar: it moves the window, and the window buttons go to the place that its `window_buttons` option gives.
`window_metrics.current().buttons` gives the side and the size of the buttons to a component. The `Window` provides it, because another platform has other buttons.
Its `width_tier` and `height_tier` give the space of the window. See [ui.md](ui.md#size-tiers).
AppKit has no function to move these buttons. `ComposiWindow` changes the frames of the native buttons and of the title bar around them, and it does that again after each resize.
In full screen, macOS has its own title bar, so the buttons are not in the box.

Each window is the root of its own layout. A `Window` inside another one is an error, because it has no place in that layout.

## The app

`composi_add_app()` makes a bundle, and signs it for this computer only. Another Mac refuses it until you sign it with your own certificate.

A notification uses `UNUserNotificationCenter`, which throws an exception in a program without a bundle. `show_notification()` thus only writes to the log there.
`LINKS` and `FILES` go into the `Info.plist`, and macOS reads it when the app is in the Applications folder or starts for the first time.
A file type has the rank `Alternate`, so the app is in "Open With" and does not replace the default app of the user.
A `GlobalShortcut` uses `RegisterEventHotKey` of Carbon. A monitor of `NSEvent` needs the permission of the user to read all keys, and this function does not.

## Layers and views

| Element | On the screen |
| --- | --- |
| `Row`, `Column`, `Box`, `Padding`, `Frame`, ... | Nothing. It exists only for the layout |
| `Text`, `Fill`, `Image` | A `CALayer` |
| `Fill` with a `Material` | An `NSVisualEffectView` that lets the clicks through |
| `Clip` | A `CALayer` around its content, or an `NSView` if the content has a view |
| `Hovered` | An `NSView` that lets the clicks through |
| `Scroll` | An `NSScrollView` |
| `Toggle`, `Slider`, `Stepper`, `Picker`, `Menu` | Layers, and an `NSView` for each part with a click, a drag, or keys |
| `SplitView` | Nothing for the panes, and an `NSView` for the line |
| `Opacity`, `Shadow`, `Tooltip`, `Cursor`, `OnDrag`, `OnKey`, `Accessibility` with a role | An `NSView` around the element |
| `Draggable`, `DropTarget` | An `NSView` around the element |
| `Sheet`, `Alert` | The same, and an `NSView` in front of the window while it is open |
| `Popover`, `Menu`, `Picker`, `DatePicker`, `ContextMenu` | The same, and an `NSPanel` for the open panel |
| `ProgressView`, `Spinner` | A `CALayer` in an `NSView` for VoiceOver |
| `SelectableText` | An `NSTextView` |
| `TextField`, `SecureField`, `TextEditor` | An `NSTextField`, an `NSSecureTextField`, or an `NSTextView` in an `NSScrollView` |
| An element with an event, such as `OnClick` | An `NSView` |

A layer is cheap, but it gets no events. A view is part of the responder chain, so AppKit finds it on a click, moves the focus to it, and shows it to VoiceOver.
The views nest as the elements do. A click on a part without a view thus goes to the nearest view around it.

## Layout

AppKit does no layout here: there is no Auto Layout and no autoresizing. One update has three steps:

1. `drain()` runs the components that changed, and the reconciler updates the elements.
2. Each window gives a frame to each of its elements, relative to the parent of the element. See [the layout package](layout.md).
3. `Placer` walks the tree and copies the frames to the layers and the views.

In step 3, an element without a layer only adds its origin to its children. An `NSView` starts a new origin at zero.
The frames move to whole pixels, so that a text and a thin line stay sharp.

An update runs when a `State` changes, when the size of the window changes, or when the window moves to a display with another scale.

## Paint order

Layers and views are siblings below one parent layer. `zPosition` has the paint order for both, so an `Overlay` can cover a view.
A click ignores layers, and goes to the view behind them.
`renderInContext` ignores `zPosition`, so do not use it for a picture of a window.

## Shapes, images, and clips

A shape is a value: `Rectangle`, `RoundedRectangle`, `Circle`, `Capsule`, or `Path`. It has no size and no color.
`Fill` paints a shape and `Clip` cuts to a shape, so both take the same ones:

```cpp
Text("3") | Padding{8} | Background{[] { Fill(Circle{}, {0.9, 0.2, 0.2}); }};
Image("me.png", Fit::Cover) | Frame{40, 40} | Clip{Circle{}};
```

A rectangle with round corners needs only the corner radius of the layer, and Core Animation draws that without a path.
A square `Circle` is such a rectangle. Only a `Path`, or a `Circle` clip that is not square, uses a `CAShapeLayer`.

An `Image` is an element and not a type of fill, because it has its own size. `Background` accepts any element, so an image works there too.
The layer scales the image, so a change of the size does not decode the file again. The file loads on the UI thread.
An SVG or a PDF has no pixels, so it draws again for each new size.

AppKit reads the SVG files, but it paints `currentColor` in black. `ImageElement` thus writes the `Foreground` into the source.
An icon set such as [Lucide](https://lucide.dev) needs nothing else. An SVG with its own colors keeps them.

`composi_add_assets(<target> assets)` in CMake copies the images of a folder and generates a key for each one: `Image(assets::icons::mic_off)`.
A wrong name is thus an error of the compiler, and not an empty place in the window. The next build finds a new file by itself.

A `Clip` also cuts the clicks. AppKit cannot put a view into a plain layer, so a `Clip` becomes a view when its content gets one.

## Styles and themes

A key is a name for a style, and a `Theme` gives the key its value. The app declares its own keys, because each app has other names:

```cpp
namespace styles::foreground { ColorKey const primary{Color{0.1, 0.1, 0.1}}; }
namespace styles::background { PaintKey const sidebar{Material{MaterialKind::Sidebar}}; }

Theme const dark{{styles::foreground::primary, Color{1, 1, 1}}};

ProvideTheme(dark, [] {
    Text("a") | Foreground{styles::foreground::primary} | Background{styles::background::sidebar};
});
```

A key is a `Local`, and `ProvideTheme` sets many of them at once. A key without a value in a theme keeps its default.
An element reads its key when the reconciler applies it. A nested theme thus also changes a `Foreground` that is outside of it.

There are two types of key, because a text cannot have a material. A `PaintKey` in a `Foreground` or in a `Border` is an error of the compiler.
A color, a material, and a key also convert to the content of a `Background`. They fill a rectangle there. Use `Fill` for another shape.

## Materials

A `Material` is the blur effect of macOS. `Blend::BehindWindow` blurs the desktop, and `Blend::WithinWindow` blurs the elements behind it.
AppKit has this effect only as a view, so a `Fill` changes between a layer and a view when its style changes.
The view cuts the effect with a mask image, because the shape can be a `Path`. The mask is new for each size.

A material follows the light or dark appearance of the system. A theme with fixed text colors must thus set `appearance` too.
A menu, a popover, and a dialog do this by themselves: a dark `Foreground` around them gives a light panel, and a light one gives a dark panel.

## Scroll

A `Scroll` offers its content the width of the visible part and no height, so the content picks its ideal height.
With `Axis::Horizontal`, it offers a height and no width. Such a scroll is only as high as its content, so it fits into a list.
AppKit does the rest: the wheel, the momentum, and the scroll bar. A scroll changes no `State` and runs no layout.
All the content has layers, also the part that is not visible. A long list thus needs a `LazyColumn` or a `LazyRow`.

AppKit drops a sideways scroll over a vertical `NSScrollView`, and the other way round. `ComposiScrollView` gives it to the scroll around it.
The start of a gesture decides which one gets it.

A `LazyColumn` creates only the rows near the visible part, with one more screen on each side. A `State` in it holds that range of rows.
A `LazyRow` does the same from left to right, with the same element.
After each layout, `App::update()` asks each `Scroll` for the rows that it needs, and drains again if the range changed.
A scroll asks too, but the answer changes only after about a half screen, so most scrolls run no layout.

A row that was never visible has an estimated height, so the scroll bar is not exact. The true height then moves the rows below it.
The `Scroll` thus keeps the first visible row in its place. The same rule applies to new rows above it and to a new width.
A row that goes far out of view loses its `State`.

The row with the focus is an exception. It stays at its place out of view, with its cursor and its input method, until the focus leaves it.
The `LazyColumn` stores the key of that row when the focus moves, and not only when the row leaves the view.
A change of the data can thus move the row to another place in the list, and the row still stays.

A `SafeAreaInset` keeps an edge free for a bar, such as the message input of a chat. The `Scroll` keeps its full size, and the list goes behind the bar.
The height of the bar becomes a content inset of the `NSScrollView`, so the scroll bar and the ends of the list stay clear of the bar.
The bar is a view, so a click on it does not go to the list. The hover looks for a bar in front too.

To start a different list at its own position, give the component that contains the `Scroll` a key: `Keyed(channel->name, message_list, channel)`.

## Text

One Core Text framesetter measures the text and draws it, so the frame always fits.
The layer has no animation. The default one fades the old text, and stretches it to the new frame when a line breaks.
A `Text` has no limit of lines. `MaxLines` sets one for a text, or for all texts inside an element.
Core Text cuts the last line and adds "…". VoiceOver still gets the whole text of a button.
`Font`, `Foreground`, and `MaxLines` are `Local` values. A `Text` reads them when the reconciler applies it, because the modifier is on the right of the `Text` call.

`SelectableText` is an `NSTextView` that nobody can edit, because the selection, the copy, and the system menu are much work without it.
It costs more than a `Text`, so it is a separate element and not a modifier. It has no scroll view, so a scroll goes to the `Scroll` around it.
Tab ignores it, as it does for a label of the system.

## Text input

The native views do the edit work: the cursor, the selection, the input methods, the spell check, and Undo. Their border, background, and focus ring are off.

A `State` holds the text. A key press writes the `State`, and the next update compares it with the text in the view.
An equal text changes nothing, so the cursor stays. A different one, for example after `draft = ""`, replaces the text, and Undo can bring the old one back.
Each input is its own component. A key press thus runs only the components that read the `State`.

If the same input gets another `State`, it starts a new Undo history. Give it a key if it must also start with a new scroll position.

## Controls and forms

[The ui package](ui.md) draws most of the controls. This package adds the parts that need AppKit:

- The lines of a `Section` are layers inside one layer, so that each line can move with its row.
- Core Animation moves the layers of a `Spinner`, and of a `ProgressView` without a value. No update runs for them.

## File dialogs and the clipboard

`open_file_dialog()` and `save_file_dialog()` are functions and not modifiers, because the action of a `MenuItem` has no element.
The dialog is a sheet of the active window. Without such a window, it is a window of its own.

`src/clipboard.hpp` has the same functions for any `NSPasteboard`. The tests use their own one, so that the clipboard of the user stays.
A path keeps its characters. `fileSystemRepresentation` would split "ü" into two, and a comparison with the original path would fail.

## Popovers, sheets, and alerts

Each one is a modifier with a `State<bool>` that says if it is open. They use only our own elements, so another platform can show the same ones.
A `Sheet` and an `Alert` stay inside the window, because they block it. A popover and a menu can go over its edge, up to the edge of the screen.

The window is the provider, so an app declares nothing for it. The content is a child of the element in the composition, and thus has its theme and its `Font`.
In the layout it is the root of its own tree, an `OverlayElement`. The layout and `Placer` ignore it at its element.
`WindowElement` places the content of the window first, and then each overlay in front of it, in the order in which they opened.
A popover needs this order, because a scroll view decides the place of its element.

### The native window of a popover or a menu

Each one has a `ComposiPopup`, an `NSPanel` without a frame. It is a child of the window of the app, so it moves with it.

On Windows, a popup only shows its elements, and the window of the app keeps the events. AppKit cannot do this, because a view gets its events from its own window.
The popup thus gets the clicks and the keys itself, and a `TextField` in it works. Only the popup in front can have the keys.
The window of the app stays the main window, so it keeps its active look. It also keeps its own first responder, so the focus is there again after the popup closes.

`owner_of()` gives the window of the app for a popup. Code that compares the window of a view must use it.

- The place of the panel counts from the corner of the free part of the screen. The screen is the one with the anchor.
- A menu closes when the user goes to another window or app, clicks on the title bar, or moves the window. A popover stays open.
- A popover behind a dialog is hidden until the dialog closes, because the dialog is in the window behind it.
- A material in a popup shows a blur of the screen, because no element is behind it. The native window fades as a whole for the same reason.

### Clicks and keys

A view of the overlay covers the whole window. It takes each click and each scroll outside of the panel:

| Behind the front overlay | Result |
| --- | --- |
| A click | Closes a popover or a menu. A dialog ignores it |
| Tab, or a `Focused` with a `State` of `true` | The focus stays in the overlay |
| `Shortcut`, `Hovered` | They do nothing |

A new overlay takes the focus, and gives it back after it closes. Escape closes a popover or a menu. A dialog needs a button with that `Shortcut`.

A popover and a dialog come and go with a short motion. A menu opens at once and fades out, as in macOS.

## Accessibility

The controls and the texts work with VoiceOver by default. `Accessibility` gives a name to an element that has no text, or a role to your own control:

```cpp
Button([] { Image("x.svg"); }, close) | Accessibility{.label = "Close"};
knob() | OnDrag{...} | Accessibility{.role = Role::Slider, .label = "Volume", .value = "40 %", .on_step = change};
```

Without a role, the label is a `Local`, and the text, the image, or the control inside takes it. An image without a label does not exist for VoiceOver.
With a role, the modifier is an `NSView`, and everything inside it is one element. `Role::Group` keeps the elements inside it.

AppKit finds only views, and a `Text` is a layer. The window, a `Scroll`, an overlay, and a group thus list their content themselves.
`accessibility_children()` walks the elements for that, and an object stands for each text and each image. The walk runs only when VoiceOver asks.

An open overlay hides the content behind it from VoiceOver. In a menu, the keyboard focus stays on the menu, and VoiceOver follows the highlight.

AppKit gives VoiceOver the cell of a native field, and not its view. `name_native_view()` thus sets the label of both.

TODO: VoiceOver reaches only the rows that a `LazyColumn` or a `LazyRow` created. The user must scroll to get the next ones.

## Animation

`Animated` moves everything inside an element to its new look when a value changes:

```cpp
Box({*on ? Align::End : Align::Start, Align::Center}, knob) | Animated{*on};
```

The value is necessary, because a resize of the window or a drag must stay immediate. Only a change of the value starts the motion.

The layout runs once, and the layers get their final frames at once. Core Animation then adds the distance to the old frame, and this distance goes to zero.
A new motion can thus start before the old one ends, and no update runs during the motion. The clicks use the final frames.
`Placer` knows the old and the new frame of each layer, so it starts the motion. An element without a layer needs none.

A `Text`, a native view, and a material move, but they do not change their size step by step. A `Path` changes its shape only if the number of its steps is the same.
An element outside of the modifier goes to its new place at once.

`Transition` is for an element that appears or disappears:

```cpp
if (*open) {
    details() | Transition{.scale = 0.95};
}
```

`AsymmetricTransition` has one `Transition` for each direction. The `delay` of `AnimationOptions` works for all the modifiers.

Before the reconciler destroys an element, it calls `Applier::will_remove()`. The C++ elements still go away at once, so no callback can write to an old `State`.
Only their native views stay. `detach()` in each destructor keeps them during such a removal, and the outermost view goes away after its animation.
That view takes no clicks, loses the focus, and does not exist for VoiceOver. `Placer` leaves it in its place.

Only the outermost element of a change moves. A `Transition` inside a new or a removed container does nothing, and the same is true for the first content of a window.
A row of a lazy stack has no transition, because a scroll adds and removes the rows.

## Pointer and keys

`OnDrag` and `OnKey` are for your own controls. AppKit sends each move to the view that got the press, so a drag continues outside of its element.
A `Drag` counts from the corner that the element has at the press, because the drag itself can move the element.

`OnKey` gets a key from the view with the focus, or from a view inside it. A key that it does not use goes to the next `OnKey` around it.
The keys have names of our own, such as `kLeftKey`, and `src/input.mm` has the AppKit codes.
The order is: a `Shortcut`, Escape for a popover or a menu, the view with the focus, and then the `OnKey` around it.

## Drag and drop

`Draggable` and `DropTarget<T>` meet by the C++ type of the value. The pasteboard cannot hold such a value, so `DragSession` keeps it, and the pasteboard gets only a mark.
Another app thus cannot read it. Only `Files` and `std::string` have a type that other apps know.

AppKit asks only the innermost view that knows the type on the pasteboard. That view thus looks for the nearest `DropTarget` around it that accepts the value.
A native text view is such a view too. It would write the path of a file into the text, so `ComposiDropTextView` asks the targets around it first. It keeps a text.
The window gives this class to a `TextField` as its editor. A `SecureField` keeps its own editor, so a file on it does not go to the target while it has the focus.

A press can become a click or a drag. The drag starts after 4 points, and `ComposiClickView` then ends its press without a click.
AppKit sends no release after that. A new press also ends an old drag, so a lost message cannot block the next one.

A drop from our own source is a move, and every other drop is a copy. A native text view deletes its text after a move.

## Menus and shortcuts

A `Menu`, a `ContextMenu`, and a `Picker` open the same panel, in an overlay. The content of the menu runs as a component while the menu is open.
A `SubMenu` opens on a click or on the right arrow key, and not on hover, because its overlay covers the first level.
A click outside closes all levels. A click in the first level closes only the second one.
The pointer and the arrow keys share one highlight. The pointer changes it only when it enters or leaves a row.

A `MenuBar` is native, because the system owns the bar. Its content runs when the menu opens, and it needs no update.
AppKit looks for a key only in the items that a menu already has. The app thus fills the menus before it gives them a key.

A `Shortcut` clicks the element inside it. `run()` sees each key before the views and the menus do.
A key without cmd or control stays with a text input. Only a `TextField` gives Return and Escape away, and not while an input method uses them.

## The system tray

The icon is an `NSStatusItem`. The window next to it is a `WindowElement` too, but its native part is an `NSPanel` that does not activate the app.
A click on the icon thus does not bring the other windows of the app to the front.

A click on the icon while the panel is open must close it. The panel loses the keys before the icon gets the click, so it stays open while a mouse button is down on the icon.
A click in another app does not always take the keys away, so a global monitor also sees it.

macOS 27 ignores `highlight:` of the button, so a layer shows that a panel is open.
Its `expandedInterfaceDelegate` does that too, but in our tests a second click on the icon did not close the panel.

`Undoable` does not work in the panel. A text input there has its own undo.

## Focus

`Focused` connects the focus of its content to a `State`, in both directions. AppKit owns the focus, and the `State` follows it.

- A write of the app moves the focus after the layout, because a new view must be in its window first.
- `ComposiWindow` reports a click or Tab from `makeFirstResponder:`. AppKit has no notification that comes after a text field gets its editor.
- During an update, a removed view loses its focus, but its `State` does not change. An input that replaces it in the same place thus gets the focus.

AppKit gives the focus to the first input of a new window. A `Focused` with a `State` of `true` changes that.

## Hover

`Hovered` writes to a `State` when the pointer enters or leaves its element. The window follows the pointer, and not each element.
AppKit sends no event if an element moves to a pointer that stands still. The window thus looks again after each update and after each scroll.

The state is false while the window is not the key window. During a drag, it keeps its last value.

## Source files of an app

Use `.cpp` files, because the headers have no Objective-C in them. In a `.mm` file, `using namespace composi` conflicts with
the old Carbon types `Component`, `Point`, `Rect`, and `Size`.
