# The ui package

This document gives the reasons behind the code in `packages/ui`. The headers say what each function does.

The package declares everything that an app uses: the widgets, the modifiers, `Window`, and `run()`. It has no platform code.
An app includes `composi/ui/widgets.hpp`, and links a platform package such as `composi::appkit` or `composi::win32`. The same source can thus run on another platform.

## The two halves

| Half | Where | Content |
| --- | --- | --- |
| Our own elements | `packages/ui/src` | The controls, the menus, the dialogs, the forms, the styles, `List`, `Table`, `SplitView`, `TabView`, `NavigationStack`, and `NavigationSplitView` |
| The platform | A platform package | The other functions of the headers, such as `Text`, `Fill`, `OnClick`, `Scroll`, and `Window` |

The headers in `composi/ui/platform` are for a platform package, and not for an app. Some declare what the platform must supply:

| Header | Content |
| --- | --- |
| `platform.hpp` | The accent color, the light or dark mode, the symbols of the keys, and the keys that go back |
| `undo_element.hpp` | It finds the history of a window. The platform connects it to the keys, and to the Edit menu |
| `calendar.hpp` | The time zone, and the names and the formats of the dates, for a `DatePicker` |
| `motion.hpp` | Motion that repeats, for a `Spinner` |
| `overlay.hpp` | A panel in front of the window. Its look and its place are in this package |
| `row_lines.hpp` | The lines between the rows of a `Section` |
| `secondary_click.hpp` | A right click |
| `system_tray.hpp` | The icon of a `SystemTray`, and the window next to it. The clicks and the place of the window are in this package |
| `open.hpp` | The links and the files from other apps. The platform gives them to this package |
| `notification.hpp` | A native notification. Its functions stay in this package, and the system knows only its key |
| `window_content.hpp` | The content of a `Window`, with the metrics of the window. The platform gives the values |
| `app_content.hpp` | The values of the system around the whole content of an app. The platform calls `refresh()` after a change |
| `look.hpp` | `drawn_click()` and `control_keys()`. Its other parts are in this package |

The others, such as `locals.hpp` and `menu_entries.hpp`, are helpers for both halves.

There is no interface class between the halves. The linker connects them, because an app has only one platform.
A function without its platform half is thus an error of the linker, and not of the app at run time.

The two halves call each other, and a linker can read a static library only once. The package is thus an `OBJECT` library in CMake,
and its code goes into the library of the platform. It cannot link alone, so its tests are in `packages/appkit/test` and `packages/win32/test`.

The `tui` package does not use it, because a terminal has no pixels.

## Controls and forms

`Toggle`, `Slider`, `Stepper`, `Picker`, `DatePicker`, `Menu`, `ProgressView`, and `Spinner` use only our own elements, so each platform shows the same ones.

A `DatePicker` is a button that opens a calendar in a `Popover`. The calendar opens and closes at once, without the motion of a `Popover`. The calendar always has the Gregorian months. The system decides the language and the first day of the week.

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

`ButtonStyle`, `ToggleStyle`, `SliderStyle`, `PickerStyle`, `ProgressViewStyle`, `TabViewStyle`, `NavigationStyle`, `ListStyle`, `TableStyle`, `ToolbarStyle`, `SearchFieldStyle`, and `DraftFieldStyle` replace the whole look of a control. Each one is a function that gets the state of the control:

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
| `NavigationStyle` | `title()`, `previous_title()`, `back_button(content)`, `actions()`, `search()`, and `screen()` | The click, the keys, and the label of the back button. The style decides where the bar is, and it knows the title of the screen before |
| `ListStyle` | `row()` | The press, the keys, the role for VoiceOver, and the scroll. The style draws one row, and it knows if the list has the focus |
| `TableStyle` | `cells()` | The same as for a `ListStyle`, and the columns, the click that sorts, and the lines that change the widths. It draws the header too |
| `SearchFieldStyle` | `input()` and `clear_button(content)` | The text input, the focus, cmd-F, and Escape |
| `DraftFieldStyle` | `input()` | The focus after a save that fails, and the hint for VoiceOver. The style draws the error |
| `PickerStyle` | `choice(index, content)` | The click, and the role for VoiceOver. The style puts the choices into a `Row`, a `Column`, or something else |

`TabView` and `NavigationStack` come with more than one style:

| Style | Look |
| --- | --- |
| `TabViewStyle::Top` | The default. Icons with their labels above the pages |
| `TabViewStyle::Segments` | Only the labels, side by side in one box |
| `TabViewStyle::Sidebar` | A list at the left of the pages |
| `NavigationStyle::Bar` | The default. The back button, the title, and the actions in one bar |
| `NavigationStyle::LargeTitle` | A large title below the bar. The back button has the title of the screen before |

A `NavigationStyle` also has the motion of a push and a pop. `with()` changes it, for our styles and for a style of the app:

```cpp
NavigationStack(...) | NavigationStyle::Bar.with(NavigationTransition::Fade);
```

`with()` takes one of three types:

| Type | Motion |
| --- | --- |
| `Transition` | Only the screen in front moves, with the same look for a push and a pop |
| `AsymmetricTransition` | The same, with `enter` for a push and `exit` for a pop |
| `NavigationTransition` | Both screens move: `.top` is the screen in front, and `.below` is the one below it |

A `NavigationTransition` has four ready versions: `Slide` (the default), `SlideUp`, `Fade`, and `None`.
A screen can have its own one, as a modifier: `Form(...) | NavigationTransition::SlideUp`. It wins over the one of the style.
The screen in front decides for a push and for a pop, and its transition also moves the screen below it.

By default, both screens slide over the whole width of the stack, side by side. Two screens without a background thus never mix.
`.offset_fraction` counts in the size of the element, so a slide does not need the width in points.

The motion is not a part of the function, because the stack puts it around the whole screen.
A change of the style at run time starts the pages or the screens again, because they get another place. The path and the selected tab stay.

`PickerStyle::Menu` is the exception. Its choices are in an overlay, so the control makes a `Menu` for it and no style draws it.

## Kept elements

The content of an `if` goes away with its `State`. `KeptAlive` hides an element without that loss.

The element keeps its children, but `Element::children()` returns none while it is hidden. The layout, the clicks, the shortcuts, and the screen reader all walk the tree with that function.
Each of them thus skips a hidden element without its own check. The platform also takes the native parts out of the window, and a native part without a window gets no event and no focus.

Some lists of a platform hold elements without a walk, such as the one of the scrolls. They skip an element that has no window.

`KeptAlive` can have a `.transition`. Its native parts then stay in the window until the end of the way out, but they get no event and no focus. On macOS, `is_in_use()` finds this state.

`TabView` puts each page into a `KeptAlive`. A page starts when it is visible for the first time, so an app does not pay for a tab that nobody opens.
An input that had the focus gets it back when its element is visible again, but only if nothing else has the focus then.
Each tab handles the arrow keys itself, because a handler around the whole view would take them from the page.

## Navigation

A `NavigationStack` shows the last route of a `NavigationPath`. The path is data in a `State` of the app, so a push, a link into the app, and a saved path are all a write.
There is no global navigator, and no route in the form of a URL. An app can make a path from a URL itself.

A route is one type of a `std::variant`. The compiler thus finds a route without a screen. A large app can put the variant of a module into its own one.

Each open screen has a number. The same route can be in the path two times, and each of them has its own `State`. `set()` keeps the numbers of the screens that stay.

Each screen has its own bar, because its title and its actions belong to it. The bar is outside of the content, so `NavigationTitle`, `NavigationActions`, `Toolbar`, and `Searchable` write to a `State` that the bar reads.
Each run of the content makes new actions. Only a component inside the bar reads them, or the content would run again without an end.

The screens below the visible one are in a `KeptAlive`. A new screen moves in with a `Transition`, and the one below it moves out with the `.transition` of its `KeptAlive`. Both come from the `NavigationStyle`.
A `NavigationTitle` is a text or any content, for example an icon and a text. The style gets it as `title()` and not as a string, and sets its font.
`has_title` tells a style if there is one. The label of a tab works the same way. The items of a `Toolbar` and the choices of a `Picker` stay texts, because a tooltip and a menu need a text.

The stack cuts its content to its own frame, so a screen does not slide over a sidebar next to it.

A screen that replaces another one, as after `select()` or `set()`, comes from the side where the other one does not go. The two thus never overlap.

### The toolbar and the search

`Toolbar` puts buttons at the end of the bar, after the `NavigationActions`. It gets a list of items and not free content, because it must know them: the last ones move into a "…" menu in a small space.

```cpp
note(id) | Toolbar{{{.title = "Star", .icon = icons::star, .action = star, .active = is_starred},
                    {.title = "Delete", .icon = icons::trash, .action = remove}}};
note_list() | Searchable{search};
```

The first layout of a list of items draws all buttons, and stores their widths. The layout can then count the buttons that fit into a new space, also the ones that are not there.
It writes the count with `after_layout()`, so the user never sees a button without space. The `Shortcut` of an item in the menu works while the menu is closed.

`Searchable` puts a `SearchField` into the bar. cmd-F gives it the focus, and Escape removes the text. The `NavigationStyle` decides where it is, with `search()`. A `SearchField` also works alone, outside of a bar.

### The split view

`NavigationSplitView` has the same path and the same screens as a `NavigationStack`. The first screen is a sidebar, and the other ones are a stack next to it.
In a narrow window, it is one stack. The app does not need two forms of its content, and a link into the app is the same path in both.

Both forms have the same tree: two panes, with the sidebar in the first one and the other screens in the second one. In the small form, both panes have the whole space, and only the front screen is visible.
No screen moves to another parent, so each one keeps its `State` when the window changes its size.

The [size tier](#size-tiers) of the window selects the form. `.split_from` is the smallest tier with both sides, and its default is `Medium`.
The other parts of an app can read the same tier, so they change together with the view. The view does not measure its own space: with something next to it, use `Expanded`.

A click in the sidebar runs `path.select(route)`, which replaces the other side at once. In the small form, the same call moves the new screen in.

With `.list`, an `Expanded` window has three columns: the first screen, the second screen, and a stack with the others. The path is still the same.

| Tier | Columns |
| --- | --- |
| `Expanded` | The sidebar, the list, and the stack |
| `Medium` | The sidebar, and a stack that starts with the list |
| `Compact` | One stack |

A click in the list runs `path.select_on(list_route, route)`, which replaces only the third column. The list has its own pane in each form, so it keeps its `State` too.
`.hidden` moves the sidebar out over the left edge, together with its line. A change of the tier has no motion.
`.placeholder` and `.detail_placeholder` fill the columns that have no screen.

## Lists

`List` shows rows that the user can select. It has its own `Scroll` and a `LazyColumn`:

```cpp
State<std::optional<int>> selected{std::nullopt};
List(ids, selected, [=](int id) { message_row(id); });
```

The type of the selection decides what the user can do:

| Selection | Result |
| --- | --- |
| `State<std::optional<Id>>` | One row |
| `State<std::vector<Id>>` | Each number of rows, with shift, cmd, and cmd-A. On Windows, Ctrl replaces cmd |
| `{selected, select}` | One row that something else holds, such as a `NavigationPath` |

The selection uses ids and not places, so it stays correct after a change of the order. A `List` does not remove the id of a row that is gone.

A press selects a row when it starts, and gives the focus to the list. The focus does not go to a row, because a row out of view does not exist.
A key can thus select a row that does not exist yet. The list gives a `RevealItem` with the key of that row to its `LazyColumn`, and the `Scroll` moves to it.

`.around_row` adds modifiers around a whole row, with the part that the `ListStyle` draws: a `Draggable`, a `DropTarget`, or a `ContextMenu`. The same modifiers in the content of a row work only on the content.
A press on one of several selected rows changes nothing until the release, because it can be the start of a drag of all of them. VoiceOver reads a row as one element.

### Tables

`Table` is a `List` with columns. Below the header it uses the same rows, so the selection, the keys, and `.around_row` are the same:

```cpp
Table(ids, selected, {
    {.title = "Name", .cell = [=](int id) { Text(file(id).name); }, .less = by_name},
    {.title = "Size", .cell = [=](int id) { Text(size_of(id)); }, .width = 80, .align = Align::End},
});
```

A click on a title sorts a copy of the ids with the `less` of the column. The app does not sort, and the selection stays correct because it uses ids. A `less` that reads a `State` sorts again after a change.

The header and each row find the widths of the columns with the same function, so they need no contact. A `TableStyle` draws both. It must thus give them the same space at the sides.
The columns without a width share the rest. A drag of a line moves space between the two columns next to it, so the table always fills its width. There is no sideways scroll.

## Undo

An `UndoHistory` is an object in the model, as a `NavigationPath` is. `run()` does an action, and adds a step to go back:

```cpp
history.run("Delete Note", {notes, path}, [=] { remove(id); });
Column(...) | Undoable{history};   // the keys, and the Edit menu of macOS
```

The history does not watch the app. It keeps the values of the named States before and after the action, so the app writes no second function.
An undo writes the whole old value back. It thus also removes a change that something else made to the same State after the step.
For such a State, a second form takes a function for the undo. The mail example uses it, because a message can become read between the move and the undo:

```cpp
history.run("Move to Trash", [=] { move_to(trash); }, [=] { move_to(inbox); });
```

A step without a change is not added, so cmd-Z always does something that the user sees.

A text input with the focus has its own undo, and cmd-Z goes to it. The dialog in front uses only an `Undoable` inside it.

## Toasts

A `Toasts` is an object in the model, as an `UndoHistory` is. An event handler shows a message, and `ShowToasts` gives the messages a place in the window:

```cpp
Window({...}, [=] { mail_screen(box) | ShowToasts{toasts}; });
toasts.show({.text = "Archived", .action = {"Undo", [=] { history.undo(); }}, .key = "change"});
toasts.show({.text = failure.message(), .role = ToastRole::Error});
```

A toast closes after 5 seconds, but not while the pointer is on one of them. An error with an action stays until the user closes it.
The window has at most three toasts, and one more closes the oldest one. A new toast replaces the open one with the same `key`.
An "Undo" needs a key, because `history.undo()` goes back one step, and that step belongs only to the last message.

VoiceOver and Narrator read each new toast. A toast does not take the focus, so use an `Alert` if the user must answer.
A `ToastStyle` changes the look: `screen() | ShowToasts{toasts} | my_toast_style`.

## The pointer

`Hovered` writes to a `State`, for the look of an element. `OnHover` runs a function after the pointer rests on an element for 0.1 seconds, for work such as a [`Preload`](query.md#preload).
`Text(name) | OnHover{action, {.delay = 0.3}}` changes the time. It uses `Hovered`, so it has no code for a platform.

## The system tray

A `SystemTray` is an icon in the menu bar of macOS, or in the taskbar of Windows. It is at the top, next to the windows:

```cpp
State window_open{true};
SystemTray(
   {
       .icon = "icons/mail.svg",
       .title = "3",
       .tooltip = "Mail",
       .menu = [=] {
           MenuItem("Open Mail", [=] { window_open = true; bring_to_front(); });
           MenuItem("Quit", quit);
       },
   },
   [=] { new_mails() | Frame{320, 400}; });
if (*window_open) {
    Window({.title = "Mail", .on_close = [=] { window_open = false; }}, [=] { mail(); });
}
```

A left click opens the content in a small window at the icon, and a right click opens the menu. Without content, both open the menu.
The menu is the one of a `ContextMenu`, so it looks the same on each platform, and its content also runs only while it is open.
Both close after a click outside, after Escape, and after a click on the icon. The content thus starts with a new `State` each time.

`run()` does not return while the app has an icon. Give the menu an item with `quit()`, because the user has no window to close.
On macOS, the app is not in the Dock while no window is open.

A change of `window_open` does nothing if the window is already open behind another app. `bring_to_front()` shows it then.

## Notifications

`show_notification()` shows a message in the corner of the screen, also while no window is open:

```cpp
show_notification({
    .title = mail.from,
    .text = mail.subject,
    .on_click = [=] { open(mail); },
    .buttons = {{"Mark as read", [=] { mark(mail); }}},
    .key = "mail-7",
});
```

It is a function and not an element, because the message stays after the event that caused it. For a message in the window, use `Toasts`.
A new notification replaces the one with the same `key`. `close_notification("mail-7")` removes it, for example after the user read the message in the app.

The functions run on the UI thread. They end with the process: on macOS, a later click only starts the app, and on Windows, the messages go away when the app quits.
A click does not open a window, so `on_click` must do that.

The system needs to know the app, so the program needs `composi_add_app()`. macOS asks the user for the permission at the first notification.

A `.link` replaces `on_click`, and it also works after the app quits:

```cpp
show_notification({.title = mail.from, .text = mail.subject, .link = "heron://mail/7"});
```

## Links and files

CMake says what the app can open, and the app says what to do:

```cmake
composi_add_app(mail NAME "Heron" ID "com.example.heron" LINKS heron FILES eml)
```

```cpp
OnOpenLink([=](Url const &url) {   // heron://mail/7?reply=yes
    if (auto const id = url.number(1); url.part(0) == "mail" && id) {
        show(*id);
    }
});
OnOpenFiles([=](std::vector<std::filesystem::path> const &files) { import(files); });
OnReopen([=] { window_open = true; bring_to_front(); });
```

They are next to the windows, and have no native part. A link that starts the app waits until the windows are there.
It also waits if no `OnOpenLink` exists, for example until the user signs in.

**Each web page can open a link of the app.** A link must thus only show something. Ask the user before it changes, sends, or deletes data.

`OnReopen` runs when the user starts the app again while it runs. An app with a `SystemTray` needs it, because the app can run without a window.

## Global shortcuts

A `GlobalShortcut` runs a function after a key in any app. It is at the top, next to the windows:

```cpp
GlobalShortcut({.key = kSpaceKey, .command = false, .option = true}, [=] { tray_open = !*tray_open; });
```

The other apps do not get this key while the element exists. If another app has it already, a line goes to the log and the key does nothing.

## Settings

A `SettingsStore` gives a `State` that has its last value again after the next start of the app:

```cpp
SettingsStore const store{"com.example.heron"};
State<double> const width = store.state("sidebar_width", 210.0);
```

Everything else is the same as for a normal `State`, so a `SplitView` can write its width into it. A value is a bool, a number, an enum, a text, or a `std::optional` of one of them.

The store has one file, `settings.json`, in a folder with its name. That folder is in `~/Library/Application Support` on macOS, and in `%LOCALAPPDATA%` on Windows.
The app writes the file one second after a change, and at the end of `run()`. These rules protect the data of the user:

- The file has only the values that changed. A new version of the app can thus change an initial value.
- A key that the app does not know stays in the file, for example after the user goes back to an older version.
- A file with an error in it gets the name `settings.json.unreadable-1`, and the app starts with the initial values.
- The file is not for a password, because other programs of the user can read it.

A window opens at its last place, and with its last size, if it has a `State` for them:

```cpp
Window({.title = "Mail", .place = store.state("window", "")}, [=] { mail(); });
```

The text is only for the platform that wrote it. If the screen of the window is gone, the system moves the window to another one.

An enum is a number in the file, so do not change the order of its values. A test can use its own file with `SettingsStore::at(path)`.

## Drafts

A `Draft` is a copy of a value, for a form with a "Save" button:

```cpp
Draft const draft = remember([=] {
    return Draft{contact, {
        .rules = {{&Contact::name, not_empty("Enter a name")}},
        .on_save = [=](Contact const &next) { history.run("Edit Contact", {contact}, [=] { contact = next; }); },
    }};
});
TextField(draft.field(&Contact::name)) | DraftField{draft, &Contact::name};
Button("Save", draft.save);
Button("Cancel", draft.reset) | Disabled{!draft.is_changed()};
```

Each member has its own `State`, so a key in one input runs only its readers. The pointer to the member is the name of the field, so the compiler finds a wrong one.

| Question | Answer |
| --- | --- |
| Is a member changed? | Its value is not equal to the original. A change back to the original is thus no change |
| Does it have an error? | The one from `set_error()`, or else the first rule that fails |
| When does the error of a rule appear? | After the user leaves the input, or after a save that fails |

`draft.save` checks the rules, shows the errors, and gives the focus to the first one. If all rules pass, `on_save` gets the value, and the draft has no changes.
The app thus never gets a value with an error, and "Save" can stay enabled while a field has one.

If something else writes the `State`, such as an undo, the fields that the user did not change take the new value. The others keep the text of the user.

A save can wait for a server. `on_save` is then a `Mutation` from [the query package](query.md), or a function with a `DraftDone` as its second parameter:

```cpp
Mutation<SaveContact> const save;
Draft const draft = remember([=] { return Draft{contact, {.on_save = save}}; });
Button("Save", draft.save) | Disabled{draft.is_saving()};
Text(draft.error());   // for example "No connection"
```

| Event | Result |
| --- | --- |
| The save starts | `is_saving()` is true. A second save and a reset do nothing |
| It succeeds | The `State` gets the new value. A member that the user changed during the save is still changed |
| It fails | The changes of the user stay, and `error()` has the text of the exception |

If something else wrote the `State` during the save, for example an `on_success` with the value of the server, the draft does not write it.

## Size tiers

`window_metrics.current()` also has `width_tier` and `height_tier`: `Compact`, `Medium`, or `Expanded`. A component uses them to select its form, as with the size classes of UIKit.

| Tier | Width | Height |
| --- | --- | --- |
| `Compact` | Less than 600 | Less than 480 |
| `Medium` | 600 to 839 | 480 to 899 |
| `Expanded` | 840 or more | 900 or more |

The `Window` provides them. A tier is not a size, so a reader runs again only when the window goes over a limit.
The layout writes a new tier with `after_layout()`, and the components and the layout run again in the same update.

A tier describes the whole window, and not the place of the component.

## The light and dark mode

`system_appearance.current()` is `Appearance::Light` or `Appearance::Dark`. A component that reads it runs again when the user changes the mode of the system:

```cpp
ProvideTheme(system_appearance.current() == Appearance::Dark ? kDark : kLight, [] { ... });
```

The app selects the theme, because only the app knows its colors. An app without a theme needs nothing: a text without a `Foreground` and a `Material` follow the system by themselves.

## Split views

`SplitView` has two panes, because a pane can contain another `SplitView`. The length belongs to one pane, and the other one gets the rest.
The pane with the length thus keeps it when the window grows.

The `State` holds the length that the user wants. The layout limits it to the space, and does not write it back.
A pane that is short in a small window thus gets its length back. A drag starts from the visible length, and stops at the limits.

The line is one point wide, but the part that takes the drag has nine points. It is in front of both panes.

`.hidden` removes the content of the pane with the length, as an `if` does. An `if` around the whole `SplitView` would also remove the other pane, with its `State`.
The line then stays just outside of the split view. An `Animated{hidden}` around the split view thus moves it together with the panes.
The two panes have the same type of node, so the reconciler matches them by their order.
