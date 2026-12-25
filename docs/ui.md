# The ui package

This document gives the reasons behind the code in `packages/ui`. The headers say what each function does.

The package declares everything that an app uses: the widgets, the modifiers, `Window`, and `run()`. It has no platform code.
An app includes `composi/ui/widgets.hpp`, and links a platform package such as `composi::appkit` or `composi::win32`. The same source can thus run on another platform.

## The two halves

| Half | Where | Content |
| --- | --- | --- |
| Our own elements | `packages/ui/src` | The controls, the menus, the dialogs, the forms, the styles, `SplitView`, and `TabView` |
| The platform | A platform package | The other functions of the headers, such as `Text`, `Fill`, `OnClick`, `Scroll`, and `Window` |

The headers in `composi/ui/platform` are for a platform package, and not for an app. Some declare what the platform must supply:

| Header | Content |
| --- | --- |
| `platform.hpp` | The accent color, and the symbols of the keys |
| `calendar.hpp` | The time zone, and the names and the formats of the dates, for a `DatePicker` |
| `motion.hpp` | Motion that repeats, for a `Spinner` |
| `overlay.hpp` | A panel in front of the window. Its look and its place are in this package |
| `row_lines.hpp` | The lines between the rows of a `Section` |
| `secondary_click.hpp` | A right click |
| `window_content.hpp` | The content of a `Window`, with the metrics of the window. The platform gives the values |
| `look.hpp` | `drawn_click()` and `control_keys()`. Its other parts are in this package |

The others, such as `locals.hpp` and `menu_entries.hpp`, are helpers for both halves.

There is no interface class between the halves. The linker connects them, because an app has only one platform.
A function without its platform half is thus an error of the linker, and not of the app at run time.

The two halves call each other, and a linker can read a static library only once. The package is thus an `OBJECT` library in CMake,
and its code goes into the library of the platform. It cannot link alone, so its tests are in `packages/appkit/test` and `packages/win32/test`.

The `tui` package does not use it, because a terminal has no pixels.

## Controls and forms

`Toggle`, `Slider`, `Stepper`, `Picker`, `DatePicker`, `Menu`, `ProgressView`, and `Spinner` use only our own elements, so each platform shows the same ones.

A `DatePicker` is a button that opens a calendar in a `Popover`. The calendar always has the Gregorian months. The system decides the language and the first day of the week.

The icons in the controls are from [Lucide](https://lucide.dev), in `src/icons.cpp`. The package has no files at run time, so each icon is the source of an SVG for `Image`.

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
`RowsElement` thus places the rows first, and then gives the places of the lines to the platform.

The header and the footer of a `Section` take a text or any content: `.header = [=] { Text("Sound"); Spacer(); Button("Reset", reset); }`.

`Disabled` is a `Local` too, but the outer one wins: `Disabled{false}` inside a disabled form changes nothing.

A `Form` does not scroll, so it also fits into a `Scroll` with other content. `GroupBox` has no lines, and is only as large as its content.

### Styles of controls

`ButtonStyle`, `ToggleStyle`, `SliderStyle`, `PickerStyle`, `ProgressViewStyle`, and `TabViewStyle` replace the whole look of a control. Each one is a function that gets the state of the control:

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
| `TabViewStyle` | `tab(index, content)` and `pages()` | The click, the keys, the role for VoiceOver, and the pages. The style decides where the tabs are |
| `PickerStyle` | `choice(index, content)` | The click, and the role for VoiceOver. The style puts the choices into a `Row`, a `Column`, or something else |

`PickerStyle::Menu` is the exception. Its choices are in an overlay, so the control makes a `Menu` for it and no style draws it.

## Kept elements

The content of an `if` goes away with its `State`. `KeptAlive` hides an element without that loss.

The element keeps its children, but `Element::children()` returns none while it is hidden. The layout, the clicks, the shortcuts, and the screen reader all walk the tree with that function.
Each of them thus skips a hidden element without its own check. The platform also takes the native parts out of the window, and a native part without a window gets no event and no focus.

Some lists of a platform hold elements without a walk, such as the one of the scrolls. They skip an element that has no window.

`TabView` puts each page into a `KeptAlive`. A page starts when it is visible for the first time, so an app does not pay for a tab that nobody opens.
Each tab handles the arrow keys itself, because a handler around the whole view would take them from the page.

## Split views

`SplitView` has two panes, because a pane can contain another `SplitView`. The length belongs to one pane, and the other one gets the rest.
The pane with the length thus keeps it when the window grows.

The `State` holds the length that the user wants. The layout limits it to the space, and does not write it back.
A pane that is short in a small window thus gets its length back. A drag starts from the visible length, and stops at the limits.

The line is one point wide, but the part that takes the drag has nine points. It is in front of both panes.

`.hidden` removes the content of the pane with the length, as an `if` does. An `if` around the whole `SplitView` would also remove the other pane, with its `State`.
The two panes have the same type of node, so the reconciler matches them by their order.
