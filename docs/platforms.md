# Platforms

This document gives the native layer for each platform, and the reasons for the choice.

| Platform | Package | Native layer | State |
| --- | --- | --- | --- |
| macOS | `appkit` | AppKit and Core Animation | Exists. See [the design](appkit.md) |
| Terminal on macOS and Linux | `tui` | The terminal | Exists |
| Windows 10, version 1809 or later | `win32` | Win32 and `Windows.UI.Composition` | Exists. See [the design](win32.md) |
| Linux | None | GTK 4 | Proposal. No code tests it |
| iOS | None | UIKit and Core Animation | Proposal. The shared packages compile for it |
| Android 10 or later | None | Android views, through JNI | Proposal. The shared packages compile for it |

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
- File dialogs, the clipboard, and drag and drop

Text input is the largest risk on each platform. An input method and a screen reader need much work without a native text view.

## Shared code

[The ui package](ui.md) has the headers for the app, and the controls that need no platform code. A platform package links it and supplies the rest.

## Windows

Win32 supplies the window and the events. `Windows.UI.Composition` shows everything inside the window.
It is the closest match for the AppKit package, because a composition visual does the work of a `CALayer`.

| Part | API |
| --- | --- |
| Window | An `HWND`, with a `DesktopWindowTarget` for the visuals |
| Layers and animation | `Visual`, and the composition animations |
| Text and shapes | DirectWrite and Direct2D |
| Material | A backdrop brush of the compositor |
| Scroll | Animations of the compositor, and our own scroll bar |
| Clicks, focus, and hover | Our own hit test, from the window messages |
| Text input | A windowless RichEdit control, which draws into our surface |
| Accessibility | UI Automation providers |
| File dialogs and clipboard | `IFileDialog`, and the clipboard functions of Win32 |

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
| File dialogs and clipboard | `GtkFileDialog` and `GdkClipboard` |

GTK must not do the layout. Our widget gives each child the frame from `Tree::layout()`.

Two features behave differently from macOS:

- On Wayland, an app cannot set the position of its window.
- Many desktops have no menu bar at the top of the screen. The `MenuBar` thus goes into the window.

The alternatives:

- **libadwaita.** It adds the GNOME look, but we draw our own controls.
- **Qt.** It has all the parts too, and it is C++. It is a larger dependency, and its LGPL or commercial license adds conditions for an app.
- **Wayland and a drawing library, such as Skia.** This gives the most control. We must then write text input, accessibility, the clipboard, and the window frame.

GTK 4 also runs on Windows. It is not the choice there, because its text input, scroll, and window do not feel native.

## Phones

The shared packages (`reactive`, `composition`, `layout`, `query`, and `ui`) compile without a change against the iOS 27.3 SDK and against the Android NDK r30.
No test links or runs them there. iOS is the first phone platform, because most of the design of `appkit` also applies to it.

Both platforms need these changes in the shared code:

| Part | Change |
| --- | --- |
| `run()` | The system owns the event loop, so `run()` does not return after the last window closes. On Android it returns at once, and the platform keeps the content |
| `SettingsStore` | `save_all_settings()` must run when the app goes to the background. The system can then end the process without a call, and the last changes are lost |
| `Window` | One window fills the screen. The size, the limits, and the place have no effect |
| `WindowMetrics` | It needs the safe area and the height of the keyboard |
| Controls | They need a second set of sizes for a finger, and a larger default font |
| `OnDrag` | A drag and a `Scroll` must agree which one gets the touch |
| `ContextMenu` | A long press opens it, because there is no right click |
| `Hovered`, `Tooltip` | They do nothing without a pointer, so no function of an app can need them |
| `NavigationStack` | It needs the swipe back of iOS, and the back gesture of Android |
| `Image` | The icons of our controls are SVG text, and neither system reads that at run time. They must become files with a key, as the assets of an app are |

`MenuBar`, `SystemTray`, `GlobalShortcut`, and `WindowDragBox` have no equivalent on a phone. They do nothing there.

The build then converts each SVG file to a format of the system. An SVG that an app makes or downloads at run time does not work on a phone.

## iOS

UIKit supplies the window and the events, and Core Animation shows the elements. A `CALayer` does the same work as in `appkit`.

| Part | API |
| --- | --- |
| Window | `UIWindow` in a `UIWindowScene` |
| Layers and animation | `CALayer` and Core Animation |
| Text and shapes | Core Text and `CAShapeLayer` |
| Material | `UIVisualEffectView`. It cannot blur what is behind the app |
| Scroll | `UIScrollView` |
| Clicks and drags | `UIGestureRecognizer` |
| Text input | `UITextField` and `UITextView` |
| Accessibility | `UIAccessibilityElement` |
| File dialogs and clipboard | `UIDocumentPickerViewController` and `UIPasteboard` |
| Drag and drop | `UIDragInteraction` and `UIDropInteraction` |

The build needs these changes:

- `if(APPLE)` in CMake also selects AppKit for iOS. It must test `CMAKE_SYSTEM_NAME`.
- `composi_add_assets()` must put the SVG files into an asset catalog, as template images that keep their vector data. UIKit then draws them sharp at each size, in the color of the `Foreground`.
  An SVG with its own colors must not be a template image.
- `composi_add_app()` needs a bundle for iOS, with a signature from a developer account for a device.

The code that `appkit` and `uikit` share, such as the text and the shapes, goes into a common folder only after the prototype works.

The alternative is Mac Catalyst or SwiftUI. Catalyst brings an iOS app to the Mac, and thus does not help here. SwiftUI has its own state and layout, and both would do the work of ours again.

## Android

An `Activity` supplies the window and the events. The app is a shared library, and a small Java part connects it to the views through JNI.
The Java part is necessary, because C++ cannot make a subclass of `View` or implement a listener.

The Java part has no widgets and no state of the app. It does the work that Core Animation does on macOS:

- C++ runs the components and the layout, and then sends all the changes of one update in one buffer, with one call.
- Java keeps a `RenderNode` for each element with a look, and applies the buffer to them.
- Java runs the animations and the scroll by itself, so a frame without an update needs no call to C++.
- A lazy stack is the exception. The scroll calls C++ when it needs new rows.

| Part | API |
| --- | --- |
| Window | An `Activity` with one `ViewGroup` of our own |
| Layers | `RenderNode`, which needs Android 10 |
| Animation | Our own, in the Java part, with a `Choreographer` callback for each frame |
| Text and shapes | `StaticLayout` and `Path` |
| Material | An opaque color. `RenderEffect` blurs only the content of its own node, and needs Android 12 |
| Scroll | Our own, in the Java part, with `OverScroller` and `EdgeEffect` |
| Clicks, drags, and keys | `MotionEvent` and `KeyEvent` |
| Text input | `EditText` |
| Accessibility | `AccessibilityNodeProvider` |
| File dialogs and clipboard | The Storage Access Framework and `ClipboardManager` |

Android has more risk than iOS, for these reasons:

- **Text needs JNI.** The layout needs the size of a text at once, so a measurement cannot wait for the buffer. A cache must keep the results by text, font, and width.
- **Animation is our own.** Android has no equivalent of the additive animations of Core Animation.
- **A file has no path.** A file dialog gives a `content://` address, but our functions give a `std::filesystem::path`. The platform must copy the file, or the functions need another type.
- **An asset has no path.** The images are inside the APK, so `Image` must read them with `AAssetManager`.
- **A rotation makes a new `Activity`.** The state must stay in the process, and the new `Activity` must connect to it.
- **The build is new.** `composi_add_app()` must make an APK: the library, the Java part, the resources, and a signature.

The alternatives:

- **Jetpack Compose.** It has its own state, reconciler, and layout, and all three would do the work of ours again.
- **`NativeActivity` and Skia.** This needs almost no Java. We must then write text input and accessibility, which are the largest risks.

## Order of work

1. For each platform, build a prototype with one `Window`, a `Text`, a `Scroll`, and a `TextField`.
2. Test the `TextField` with a Japanese input method and with a screen reader.
3. If the test fails, use the second choice: WinUI 3 on Windows, or Qt on Linux.
   On Windows, a Chinese input method works. The test with a screen reader did not run yet.
4. Add the other elements.

For the phones, these steps come first:

1. Move the icons of our controls from SVG text to files, and let `composi_add_assets()` make the asset catalog.
2. Change `run()`, and save the settings when the app goes to the background.
3. Build the iOS prototype. Add a `Button`, and an `OnDrag` inside a `Scroll`. Test the keyboard, the safe area, and VoiceOver.
4. Add the touch sizes and the gestures to `ui`. Run the notes example on an iPhone, because it already has a form for a narrow window.
5. Build the Android prototype with the same elements. Measure a long list first, because the text calls through JNI can make it slow. Test TalkBack.
6. If the list is too slow with the cache, measure the texts of the new rows together, with one call before the layout.
