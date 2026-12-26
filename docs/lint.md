# The linter

This document lists the rules for the code of this repository, and gives the reasons. The code of the linter is in `tools/lint`.

| Command | Result |
| --- | --- |
| `pnpm lint` | Check the rules and the format |
| `pnpm lint:fix` | Fix the line breaks and the format, then show the problems that you must fix |
| `./build/debug/tools/lint/composi_lint examples/mail` | Check only the files whose path starts with this text |

`pnpm test` checks the rules too, but not the format.

## The rules

| Rule | Text | Reason |
| --- | --- | --- |
| `capture-by-value` | Content, handlers, and effects capture with `[=]` | They run later, and a reference can be dead by then |
| `keyed-loop` | A component in a loop needs `Keyed()` | Without a key, its state moves to another row |
| `body-order` | A component body has one order: see below | The reader finds each part at the same place |
| `no-write-in-body` | A component body writes no `State` and calls no `Mutation` | The body can run many times |
| `no-peek-in-body` | A component body reads a `State` with `*` | `peek()` does not subscribe, so the element stays old |
| `package-layers` | A package uses only the packages below it | `ui` must work without a platform |
| `theme-colors` | The colors of an example are in `theme` or `style` files | A color with a name can change with the appearance |
| `public-doc` | Each public type of a package has a `///` comment | The header is the documentation |
| `const-after-type` | `int const`, and not `const int` | One form in the whole repository |
| `one-modifier-per-line` | A chain with two or more modifiers has one on each line | A diff shows the one that changed |
| `split-arguments` | If a function is not the last argument, each argument has its own line | The end of the function is easy to find |
| `split-parameters` | A function with two or more parameters has one on each line | A diff shows the one that changed |
| `split-fields` | A struct initializer with two or more fields has one on each line, such as `{.width = 1, .height = 2}` | A diff shows the field that changed |
| `split-lists` | A list of lists, such as a map or a vector of structs, has one item on each line | A diff shows the item that changed. A point, a size, or a color can stay, such as `Rect{{0, 0}, {20, 10}}` |
| `many-arguments` | A call or a list with three or more arguments has one on each line | A diff shows the one that changed. A list of only numbers can stay, such as `Padding{12, 4, 12, 10}` |
| `long-line` | A line with more than 100 characters has one argument on each line. A call with a list of more than one line has this too | A long call is hard to read. A long text or a long condition can stay |

The first five rules need the types of the code. They check the files of the last build, and they skip the tests.

## The order of a component body

1. The environment, which is `current()` of a `Local`
2. `State`, and what holds one: `remember()`, `Draft`, `NavigationPath`, `UndoHistory`, `Toasts`, and `SettingsStore`
3. `Derived`
4. `Query`, `PagedQuery`, `Mutation`, and `Preload`
5. Local variables, and the loops that fill them
6. Effects
7. The tree

Each part can use the parts above it: a `Query` takes a `State` for its input, and a local variable reads the value of the `Query`.
A variable can come later if it needs something below its place. For example, a `Draft` can save with a `Mutation`, so it comes after it.
A check that leaves the body, such as `if (!note) { return; }`, can be at any place. The order starts again after it.

## An exception

Write the name of the rule and the reason. The comment is on the same line, or alone on the line before:

```cpp
Foreground{rgb(0xeb459e)}; // composi-lint: allow(theme-colors) the color of a person
```

An exception without a reason does not work.

## The format

`.clang-format` puts each body with code on its own lines. Only an empty body stays on one line.
The members that a constructor sets come below it, one on each line.
`split-parameters` includes the function of a `Component`. The parameters of any other lambda can stay on one line.

clang-format cannot make the line breaks of `one-modifier-per-line`, `split-arguments`, `split-parameters`, `split-fields`, `split-lists`, `many-arguments`, and `long-line`, so the linter adds them, and clang-format indents them.

## libclang

The linter uses `libclang`, because Xcode has this library and does not have `clang-tidy`. The headers in `tools/lint/vendor` are from LLVM 21, because Xcode does not have them.
On Windows, the library comes with LLVM, in the folder of the compiler. CMake copies its DLL next to the linter, because Windows has no RPATH.

Only the files of the last build have types. The first five rules thus check `appkit` only on macOS, and `win32` only on Windows.

## Add a rule

1. Create `tools/lint/src/rules/<name>.cpp`. Use `check_file` for a rule without types, and `check_program` for a rule with types.
2. Add the rule to `rule.hpp` and to `rules.cpp`.
3. Add a test with code that breaks the rule and code that follows it, in `tools/lint/test/rules_test.cpp`.
4. Add a row to the table above.
