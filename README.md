# composi

A C++23 library for user interfaces. Components are functions, state is a value with a handle, and children are plain calls in a lambda.

```cpp
Component const counter([] {
    State count{0};

    Row([=] {
        Button("-", [=] { count = *count - 1; });
        Text(std::to_string(*count));
        Button("+", [=] { count = *count + 1; });
    });
});
```

The core has no widgets. A platform package supplies them through an `Applier`. `appkit` is the platform for macOS and `win32` is the one for Windows ([example](examples/appkit/main.cpp)), and `tui` is the platform for a terminal ([example](examples/terminal/main.cpp)).

This is a monorepo. pnpm runs the scripts. CMake and Ninja build the code.

## Three rules

1. Capture with `[=]`. The content of a container runs after the component body returns.
2. Use `Keyed()` for a component in a loop.
3. Give each parameter that an effect captures as a key: `Effect(id, [=] { ... })`.

## Packages

| Package | CMake target | Content |
| --- | --- | --- |
| [`@composi/reactive`](packages/reactive) | `composi::reactive` | `State`, `Derived`, `remember`, `Effect`, `post`, and the drain. See [the design](docs/reactive.md) |
| [`@composi/composition`](packages/composition) | `composi::composition` | `Component`, `Local`, `effect`, the reconciler, and the `Applier` interface. See [the design](docs/composition.md) |
| [`@composi/layout`](packages/layout) | `composi::layout` | `Row`, `Column`, `LazyRow`, `LazyColumn`, `Box`, `Spacer`, `Padding`, `Frame`, `Background`, and `Overlay`. It has no platform code. See [the design](docs/layout.md) |
| [`@composi/query`](packages/query) | `composi::query` | `Query`, `PagedQuery`, `Mutation`, `QueryClient`, and `ProvideQueries`: a component that loads and changes data on another thread, with a cache and optimistic updates. It has no platform code. See [the design](docs/query.md) |
| [`@composi/ui`](packages/ui) | `composi::ui` | Everything that an app uses in a window: `Window`, `WindowDragBox`, `Text`, `SelectableText`, `TextField`, `TextEditor`, `Button`, `Label`, `Toggle`, `Slider`, `ProgressView`, `Spinner`, `Stepper`, `Picker`, `DatePicker`, `SecureField`, `Link`, `Divider`, `LabeledContent`, `GroupBox`, `Section`, `Form`, `List`, `LoadMoreRow`, `Table`, `Toolbar`, `SearchField`, `UndoHistory`, `Undoable`, `Toasts`, `ShowToasts`, `SettingsStore`, `Draft`, `DraftField`, `SplitView`, `KeptAlive`, `TabView`, `NavigationStack`, `NavigationSplitView`, `Disabled`, `Menu`, `ContextMenu`, `MenuBar`, `SystemTray`, `Shortcut`, `GlobalShortcut`, `OnOpenLink`, `OnOpenFiles`, `OnReopen`, `show_notification`, `OnDrag`, `Draggable`, `DropTarget`, `OnKey`, `Popover`, `Sheet`, `Alert`, `Opacity`, `Shadow`, `Tooltip`, `Cursor`, `Fill`, `Image`, `Scroll`, `SafeAreaInset`, `Font`, `Foreground`, `ProvideTheme`, `system_appearance`, `Material`, `MaxLines`, `OnClick`, `Focused`, `Hovered`, `OnHover`, `Clip`, the file dialogs, the clipboard, `run`, and `quit`. It has no platform code. See [the design](docs/ui.md) |
| [`@composi/appkit`](packages/appkit) | `composi::appkit` | The macOS platform for `ui`. An app links it, and includes only the headers of `ui`. See [the design](docs/appkit.md) |
| [`@composi/win32`](packages/win32) | `composi::win32` | The Windows platform for `ui`. It needs Windows 10, version 1809 or later. See [the design](docs/win32.md) |
| [`@composi/tui`](packages/tui) | `composi::tui` | The terminal platform for macOS and Linux: `Column`, `Row`, `Text`, `Button`, `TextField`, `run`, and `every` |

`composition` links `reactive`. `layout`, `query`, and `tui` link `composition`. `ui` links `layout`, and `appkit` and `win32` link `ui`. An app calls `composi_add_app` in CMake, which links the one for its system:

```cmake
add_executable(mail main.cpp)
composi_add_app(mail NAME "Heron" ID "com.example.heron" ICON icon.png)
composi_add_assets(mail assets)
```

The result is `Heron.app` on macOS and `Heron.exe` on Windows, with a name, an ID, an icon, and a version. The target `mail_run` starts it.
A program without them, such as a small test, can call only `composi_link_native(<target>)`.

See [the platforms](docs/platforms.md) for the reasons, and for the proposals for Linux, iOS, and Android.

## Commands

You need CMake 3.25 or later, Ninja, pnpm, and a C++23 compiler. The first configure downloads GoogleTest.
On Windows, the compiler must be clang, with the C++ tools of Visual Studio and the Windows SDK. The terminal example and the benchmark do not run there.

| Command | Result |
| --- | --- |
| `pnpm build` | Build all packages in debug mode |
| `pnpm test` | Build, then run all tests |
| `pnpm example` | Build and run the terminal example |
| `pnpm example:appkit` | Build and run the small example with a window |
| `pnpm example:chat` | Build and run a chat window, which tests the layout with many elements |
| `pnpm example:controls` | Build and run a window with all the controls |
| `pnpm example:mail` | Build and run a mail window with folders, a message list, and a reader, in one, two, or three columns |
| `pnpm example:notes` | Build and run a notebook that shows the navigation: one, two, or three columns, a stack, and the transitions |
| `pnpm lint` | Check the rules and the format of the code. See [the rules](docs/lint.md) |
| `pnpm lint:fix` | Fix the line breaks and the format |
| `pnpm benchmark` | Measure an update of a window with many rows, in release mode |
| `pnpm test:release` | Run all tests in release mode |
| `pnpm test:asan` | Run all tests with AddressSanitizer and UBSan |
| `pnpm test:tsan` | Run all tests with ThreadSanitizer |
| `pnpm --filter @composi/reactive test` | Run the tests of one package |

## Add a package

1. Create `packages/<name>` with `include/composi/<name>/`, `src/`, and `test/`.
2. Add a `CMakeLists.txt` with `composi_add_package(<name> DEPS composi::<dependency>)`.
3. Copy a `package.json` from another package, and change the name in it.
4. Add the directory to the root `CMakeLists.txt`, after its dependencies.

## Source

The code comes from `package/core` in the `snowowl` repository, at commit `a827fca2`. This repository removed the game thread and the worker pool.
