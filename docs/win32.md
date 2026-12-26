# The win32 package

This document gives the reasons behind the code in `packages/win32`. The headers say what each function does.

The package is the Windows platform for [the ui package](ui.md). Win32 supplies the window and the messages. `Windows.UI.Composition` shows everything inside the window.
Direct2D and DirectWrite draw the text and the shapes. The build needs clang, with the libraries of Visual Studio and the Windows SDK.

## Windows versions

The minimum is Windows 10, version 1809 (build 17763). `Compositor.CreateGeometricClip` sets it, because each clip with a shape needs that function.

Windows 10 differs from Windows 11 in these parts:

- The font is Segoe UI, and not Segoe UI Variable.
- A material does not blur the desktop or the content behind a popup.

Windows 8 has only DirectComposition, and Windows 7 has no compositor for the content of a window. Each one needs another native layer, so the package does not support them.

## Elements

| Element | Native part |
| --- | --- |
| `Window` | An `HWND` with a `DesktopWindowTarget` |
| `Text`, `Image`, and a `Fill` with a path | A `SpriteVisual` with a surface that Direct2D draws |
| A `Fill` with a rectangle or round corners | A brush of the compositor, so it needs no surface |
| `Material` | A backdrop brush of the compositor, with a tint in front |
| `Scroll` | A visual with a clip, and our own scroll bar |
| `TextField`, `SecureField`, `TextEditor`, `SelectableText` | A RichEdit control without a window, which draws into our surface |
| `MenuBar` | Our own menus below the title bar |
| `SystemTray` | `Shell_NotifyIcon`, and a `Window` without a frame |
| `show_notification` | `ToastNotification`. The registry gets the name and the icon of the app at the first one |
| `GlobalShortcut` | `RegisterHotKey`, with a hidden window |
| The place of a `Window` | `GetWindowPlacement` and `SetWindowPlacement` |
| File dialogs | `IFileDialog` |

A layout element, such as a `Row`, has no visual.

## Events

Windows knows only the one `HWND`. The window thus finds the `Visual` below the pointer itself, and gives the event to the ones around it until one uses it.
The focus, the hover, and the order of Tab also belong to the window.

The work for later runs from the messages of a hidden window, and not from our own loop.
Windows has its own loop during a resize, a drag, and a file dialog, and the app thus also updates then.

## Menus and popovers

A menu or a popover can go over the edge of its window, so it has a native window of its own. That window only shows it, and it never gets the focus.
Its elements stay in the window of the app: their places count from there, and the popup gives each event of the pointer to its owner.
The keys, the focus, and a screen reader thus work as for the other elements.

The free space is the screen without the taskbar. It takes the monitor of its anchor, and keeps the scale of its window.
A menu closes when the user goes to another app, or moves the window. A popover stays open, and follows its window.

A `Sheet` and an `Alert` stay inside the window, because they block it. A popover behind them is hidden until they close.

## Window buttons

Without a title bar, the window draws its own minimize, maximize, and close buttons in the top right corner. The snap layouts of Windows 11 work with them.
Each one has the size of a normal title bar: 46 x 32 points.

A `WindowDragBox` keeps its content clear of them. Only the layout knows which box is in the corner, so the window does the layout, and then again if the space changed.
The `window_buttons` option of a box has no effect. An app without a box must keep the corner free itself.
`window_metrics.current().buttons` has their side and their size.

## Scale

A frame is in points, and a visual is in pixels. The `Placer` puts each frame on whole pixels.
A window gets the scale of its monitor, and draws again when it moves to a monitor with another one.

RichEdit does not follow the monitor. It measures with the scale of the whole system, so its fonts and its picture need a correction.
Its natural size does not match the lines that it draws. DirectWrite thus measures a text input, and a test compares the result with the lines of the control.

## Animation

The compositor runs each motion, so the app has no work during it. A new motion starts from what the user sees.
The same is true for a scroll: the app knows the final offset at once, and a lazy stack creates its items before they are visible.

## Accessibility

A screen reader also sees only the one `HWND`. Each part that a user can read or use thus has a UI Automation provider.
A provider can live longer than its element, and then each call fails.

## Links and files

`run()` writes the `LINKS` and the `FILES` of `composi_add_app()` into the registry of the user, below `HKCU\Software\Classes`. An installer must remove them again.
A file type is only in "Open with", because the user decides which app is the default.

Windows starts a new process for each link and for each file. Such an app thus has one process: the second one finds the first one with a mutex, sends it the request with `WM_COPYDATA`, and ends.
A second start without a request runs the `OnReopen` of the first process. An app without `LINKS` and `FILES` can run more than one time.

A web page can write the text of a link, so the program reads nothing from the command line after a link.

A notification with a link stays after the app quits. Its buttons do nothing then, but on macOS they open the link.

## Differences from macOS

- The Command key is Ctrl.
- The `MenuBar` is in the window. A window without a title bar has no place for it, so Alt or F10 opens it as a menu.
- The `title` of a `SystemTray` is not visible. Windows 11 puts a new icon behind the arrow in the taskbar until the user moves it.
- The window buttons are always in the top right corner, and an app cannot move them.
- An `Image` cannot show a PDF.
- A `TextEditor` has no scroll bar.
- A screen reader gets the whole text of an input, but not the place of the cursor in it. A `TextPattern` provider is missing.

## Not tested

These parts still need a test:

- `OnOpenLink`, `OnOpenFiles`, `OnReopen`, and the link of a notification. Their code was not compiled yet
- Windows 10, version 1809
- The Japanese input method. The Chinese one works
- A real screen reader, such as Narrator
- A touch screen
- A window that moves between monitors with different scales
