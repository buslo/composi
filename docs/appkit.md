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

Each window is the root of its own layout. A `Window` inside another one is an error, because it has no place in that layout.

## Layers and views

| Element | On the screen |
| --- | --- |
| `Row`, `Column`, `Box`, `Padding`, `Frame`, ... | Nothing. It exists only for the layout |
| `Rectangle`, `Text` | A `CALayer` |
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

## Text

One Core Text framesetter measures the text and draws it, so the frame always fits.
`Font` and `TextColor` are `Local` values. A `Text` reads them when the reconciler applies it, because the modifier is on the right of the `Text` call.

## Source files of an app

Use `.cpp` files, because the headers have no Objective-C in them. In a `.mm` file, `using namespace compose` conflicts with
the old Carbon types `Component`, `Point`, `Rect`, and `Size`.
