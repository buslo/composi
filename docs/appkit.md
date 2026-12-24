# The appkit package

This document gives the reasons behind the code in `packages/appkit`. The headers say what each function does.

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
Without `on_close`, the window closes immediately. `run()` returns after the last window closes, and each effect gets its cleanup.

`min_width`, `min_height`, `max_width`, and `max_height` limit the size of the content. The title bar is not part of that size.
AppKit applies the limits only when the user changes the size. `WindowElement` applies them to `width` and `height`, and to the current size when a limit changes.

`.title_bar = false` hides the bar and the title. The content then starts at the top edge, below the three window buttons, so keep the top left corner free.
The title still names the window for Mission Control and VoiceOver.

A `WindowDragBox` replaces the title bar: it moves the window, and the window buttons go to the place that its `window_buttons` option gives.
AppKit has no function to move these buttons. `ComposeWindow` changes the frames of the native buttons and of the title bar around them, and it does that again after each resize.
In full screen, macOS has its own title bar, so the buttons are not in the box.

Each window is the root of its own layout. A `Window` inside another one is an error, because it has no place in that layout.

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
| `DatePicker` | An `NSDatePicker` |
| `Opacity`, `Shadow`, `Tooltip`, `Cursor`, `OnDrag`, `OnKey`, `Accessibility` with a role | An `NSView` around the element |
| `Popover`, `Sheet`, `Alert`, `ContextMenu` | The same, and an `NSView` in front of the window while it is open |
| `ProgressView`, `Spinner` | A `CALayer` in an `NSView` for VoiceOver |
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

`compose_add_assets(<target> assets)` in CMake copies the images of a folder and generates a key for each one: `Image(assets::icons::mic_off)`.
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

## Scroll

A `Scroll` offers its content the width of the visible part and no height, so the content picks its ideal height.
With `Axis::Horizontal`, it offers a height and no width. Such a scroll is only as high as its content, so it fits into a list.
AppKit does the rest: the wheel, the momentum, and the scroll bar. A scroll changes no `State` and runs no layout.
All the content has layers, also the part that is not visible. A long list thus needs a `LazyColumn` or a `LazyRow`.

AppKit drops a sideways scroll over a vertical `NSScrollView`, and the other way round. `ComposeScrollView` gives it to the scroll around it.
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

## Text input

The native views do the edit work: the cursor, the selection, the input methods, the spell check, and Undo. Their border, background, and focus ring are off.

A `State` holds the text. A key press writes the `State`, and the next update compares it with the text in the view.
An equal text changes nothing, so the cursor stays. A different one, for example after `draft = ""`, replaces the text, and Undo can bring the old one back.
Each input is its own component. A key press thus runs only the components that read the `State`.

If the same input gets another `State`, it starts a new Undo history. Give it a key if it must also start with a new scroll position.

## Controls and forms

`Toggle`, `Slider`, `Stepper`, `Picker`, `Menu`, `ProgressView`, and `Spinner` use only our own elements, so another platform can show the same ones.
Their `.cpp` files have no AppKit code. `src/platform.hpp` has the two things that they need from the system: the accent color, and the symbols of the keys.
A `Spinner`, and a `ProgressView` without a value, also need `src/motion.hpp`. Core Animation moves their layers, so no update runs for them.
`DatePicker` is still native, because it needs a calendar.

A `Toggle` and the segments of a `Picker` animate a change of their value, with `Animated` in their style.

A `State` holds the value of a control, as for a text input. Each control is its own component, so a drag runs only the readers of the `State`.

The others are made of the layout elements, `Text`, and `Fill`:

```cpp
Form([=] {
    Section("Sound", [=] {
        Toggle("Microphone", microphone);
        LabeledContent("Volume", [=] { Slider(volume, {.max = 100, .step = 5}); });
    });
});
```

`Local` values connect them. A `Section` tells a `Toggle` and a `Picker` to go to the right edge.
A `LabeledContent` gives its title to the control inside it for VoiceOver, and aligns a `TextField` to the right.

A `Section` draws a line between two rows. Only the layout knows the rows, because a component can declare none or many.
`RowsElement` thus places the rows first, and then gives the places of the lines to one layer.

The header and the footer of a `Section` take a text or any content: `.header = [=] { Text("Sound"); Spacer(); Button("Reset", reset); }`.

`Disabled` is a `Local` too, but the outer one wins: `Disabled{false}` inside a disabled form changes nothing.

A `Form` does not scroll, so it also fits into a `Scroll` with other content. `GroupBox` has no lines, and is only as large as its content.

### Styles of controls

`ButtonStyle`, `ToggleStyle`, `SliderStyle`, `PickerStyle`, and `ProgressViewStyle` replace the whole look of a control. Each one is a function that gets the state of the control:

```cpp
ToggleStyle const square_toggle_style{[](ToggleStyleConfiguration const &configuration) {
    Fill(RoundedRectangle{4}, configuration.is_on ? green : gray) | Frame{20, 20};
}};
Form(...) | square_toggle_style;   // each Toggle in the form
```

The style is a `Local`, so the nearest one wins. A style in the call wins over it, so `ButtonStyle::Primary` in a dialog stays blue.
The control puts the click, the keys, and the `Accessibility` around the drawing. A style thus cannot break them.

The style draws the pressed and the disabled state too. An `OnClick` of the app still becomes pale by itself, because it has no style.
A style runs as its own component, and can thus have a `State`, for example for `Hovered`. Another style starts with a new one.

A `Menu` and a `Picker` use `ButtonStyle::Normal`, because a style for a button does not know the arrow.

In some controls, the place of a part depends on the value. The configuration then has a function that places what the style draws:

| Style | Function | The control adds |
| --- | --- | --- |
| `SliderStyle` | `place_parts({.track, .filled, .knob})` | The places from the value, and the drag. It measures the knob, so the knob can have any size |
| `ProgressViewStyle` | `place_parts({.track, .filled, .shape})` | The length from the value, and the motion without a value. A style that is not a bar does not call it |
| `PickerStyle` | `choice(index, content)` | The click, and the role for VoiceOver. The style puts the choices into a `Row`, a `Column`, or something else |

`PickerStyle::Menu` is the exception. Its choices are in an overlay, so the control makes a `Menu` for it and no style draws it.

## Popovers, sheets, and alerts

Each one is a modifier with a `State<bool>` that says if it is open. They are panels in the same window, and not native windows.
They use only our own elements, so another platform can show the same ones. A panel cannot go past the edge of the window.

The window is the provider, so an app declares nothing for it. The content is a child of the element in the composition, and thus has its theme and its `Font`.
In the layout it is the root of its own tree, an `OverlayElement`. The layout and `Placer` ignore it at its element.
`WindowElement` places the content of the window first, and then each overlay in front of it, in the order in which they opened.
A popover needs this order, because a scroll view decides the place of its element.

The view of an overlay covers the whole window. It takes each click and each scroll outside of the panel:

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

## Menus and shortcuts

A `Menu`, a `ContextMenu`, and a `Picker` open the same panel, in an overlay. The content of the menu runs as a component while the menu is open.
A `SubMenu` opens on a click or on the right arrow key, and not on hover, because its overlay covers the first level.
A click outside closes all levels. A click in the first level closes only the second one.
The pointer and the arrow keys share one highlight. The pointer changes it only when it enters or leaves a row.

A `MenuBar` is native, because the system owns the bar. Its content runs when the menu opens, and it needs no update.
AppKit looks for a key only in the items that a menu already has. The app thus fills the menus before it gives them a key.

A `Shortcut` clicks the element inside it. `run()` sees each key before the views and the menus do.
A key without cmd or control stays with a text input. Only a `TextField` gives Return and Escape away, and not while an input method uses them.

## Focus

`Focused` connects the focus of its content to a `State`, in both directions. AppKit owns the focus, and the `State` follows it.

- A write of the app moves the focus after the layout, because a new view must be in its window first.
- `ComposeWindow` reports a click or Tab from `makeFirstResponder:`. AppKit has no notification that comes after a text field gets its editor.
- During an update, a removed view loses its focus, but its `State` does not change. An input that replaces it in the same place thus gets the focus.

AppKit gives the focus to the first input of a new window. A `Focused` with a `State` of `true` changes that.

## Hover

`Hovered` writes to a `State` when the pointer enters or leaves its element. The window follows the pointer, and not each element.
AppKit sends no event if an element moves to a pointer that stands still. The window thus looks again after each update and after each scroll.

The state is false while the window is not the key window. During a drag, it keeps its last value.

## Source files of an app

Use `.cpp` files, because the headers have no Objective-C in them. In a `.mm` file, `using namespace compose` conflicts with
the old Carbon types `Component`, `Point`, `Rect`, and `Size`.
