# Platforms

This document gives the native layer for each platform, and the reasons for the choice.

| Platform | Package | Native layer | State |
| --- | --- | --- | --- |
| macOS | `appkit` | AppKit and Core Animation | Exists. See [the design](appkit.md) |
| Terminal on macOS and Linux | `tui` | The terminal | Exists |
| Windows | None | Win32 and `Windows.UI.Composition` | Proposal. No code tests it |
| Linux | None | GTK 4 | Proposal. No code tests it |

## What a platform supplies

The components, the state, and the layout have no platform code. Most of the controls use only our own elements.
A platform thus supplies these parts:

- Windows, and the event loop
- Text, shapes, images, and materials
- Clicks, drags, keys, hover, and focus
- Scroll
- Text input, with input methods, selection, and Undo
- Accessibility
- Animation of the position, the size, and the opacity

Text input is the largest risk on each platform. An input method and a screen reader need much work without a native text view.

## Shared code

These files have no AppKit code, but they are in `packages/appkit`:

- `src/drawn_controls.cpp`
- `src/styled_controls.cpp`
- `src/menu_panel.cpp`
- `src/menu_entries.cpp`
- `src/style.cpp`

A second platform needs them too. They must thus move to a common package, with the public headers that they use.
`src/platform.hpp`, `src/motion.hpp`, and `src/overlay.hpp` declare most of what the controls need from a platform.

## Windows

Win32 supplies the window and the events. `Windows.UI.Composition` shows everything inside the window.
It is the closest match for the AppKit package, because a composition visual does the work of a `CALayer`.

| Part | API |
| --- | --- |
| Window | An `HWND`, with a `DesktopWindowTarget` for the visuals |
| Layers and animation | `Visual`, and the composition animations |
| Text and shapes | DirectWrite and Direct2D |
| Material | The Mica or Acrylic backdrop from DWM. The system backdrop attribute needs Windows 11 |
| Scroll | `InteractionTracker`, and our own scroll bar |
| Clicks, focus, and hover | Our own hit test, from the window messages |
| Text input | A windowless RichEdit control, which draws into our surface |
| Accessibility | UI Automation providers |
| `DatePicker` | Our own calendar |

The alternatives:

- **WinUI 3 with XAML markup.** The components already describe the tree, so the markup has no use.
- **WinUI 3 from C++, without markup.** This is the second choice. It supplies text input, scroll, a date picker, and most of the accessibility.
  The app then depends on the Windows App SDK. The XAML framework also runs its own layout, so each element needs a place in a `Canvas`.
- **The Win32 controls, such as `EDIT`.** A child window does not mix with the visuals, so a clip or an opacity does not apply to it.

## Linux

GTK 4 supplies the window, the events, and the drawing. Our own `GtkWidget` subclasses replace the views.
Linux has no equivalent of Core Animation for the content of a window. A toolkit thus does more work here than on Windows.

| Part | API |
| --- | --- |
| Window | `GtkWindow`, on Wayland and X11 |
| `WindowDragBox` | `GtkWindowHandle` and `GtkWindowControls` |
| Layers | The elements add render nodes in the `snapshot` function of a widget |
| Animation | Our own, with a tick callback for each frame |
| Text and shapes | Pango and `GskPath` |
| Material | An opaque color, because GTK has no function to blur the desktop |
| Scroll | `GtkScrolledWindow`, with our own content widget |
| Clicks, keys, focus, and hover | The event controllers of GTK |
| Text input | `GtkText`, `GtkPasswordEntry`, and `GtkTextView` |
| Accessibility | `GtkAccessible` |
| `DatePicker` | `GtkCalendar` |

GTK must not do the layout. Our widget gives each child the frame from `Tree::layout()`.

Two features behave differently from macOS:

- On Wayland, an app cannot set the position of its window.
- Many desktops have no menu bar at the top of the screen. The `MenuBar` thus goes into the window.

The alternatives:

- **libadwaita.** It adds the GNOME look, but we draw our own controls.
- **Qt.** It has all the parts too, and it is C++. It is a larger dependency, and its LGPL or commercial license adds conditions for an app.
- **Wayland and a drawing library, such as Skia.** This gives the most control. We must then write text input, accessibility, the clipboard, and the window frame.

GTK 4 also runs on Windows. It is not the choice there, because its text input, scroll, and window do not feel native.

## Order of work

1. Move the shared code to a common package. The AppKit tests must still pass.
2. For each platform, build a prototype with one `Window`, a `Text`, a `Scroll`, and a `TextField`.
3. Test the `TextField` with a Japanese input method and with a screen reader.
4. If the test fails, use the second choice: WinUI 3 on Windows, or Qt on Linux.
5. Add the other elements.
