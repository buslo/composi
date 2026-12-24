# The reactive package

This document gives the reasons behind the code in `packages/reactive`. The headers say what each function does.

## The model

- A **cell** holds a value. `State` writes a cell. `Derived` computes a cell from other cells.
- A **scope** is a function that runs again when a cell that it read changes.
- A write is **staged** until the next **commit**. A scope reads the committed value, so all scopes in one frame see the same values.
- Code without a scope, such as an event handler, reads the newest value. Two writes in one handler thus build on each other.
- A **drain** commits the staged writes and runs the queued scopes, until no work is left.

## State

```cpp
Component const counter([] {
  State count{0}; // the component keeps the value between runs
  Button("+", [=] { count += 1; });
});

struct Settings {
  State<bool> dark{false}; // a model owns its own state
};
```

### Changes

| Code | Result |
| --- | --- |
| `count = 5` | Writes a value |
| `count += 1`, `count -= 1` | Changes the newest value |
| `todos->push_back(todo)` | Calls a member on a copy, and writes the copy back at the end of the statement |

A `->` that changes nothing writes nothing, so `draft->empty()` is a safe read. In a component body it also subscribes the component.
In an effect, a change through `->` thus starts that effect again. Use `=` or `+=` there.

**Warning:** each `->` makes a new copy that dies at the end of the statement. Do not keep an iterator, a pointer, or a reference from it.
`find(todos->begin(), todos->end(), x)` compares iterators of two different copies. Read the value first: `auto items = *todos;`.

### Lifetime

The constructor looks at the active scope. With a scope, it returns the cell that belongs to this place in the source code.
Without one, it creates a new cell. An event handler, a global, and the factory of `remember()` have no scope.

Create a model in a component with `remember([] { return Settings{}; })`. All its state then lives and dies with the model.

## The source files

| File | Content |
| --- | --- |
| `cell.cpp` | The links from a cell to its scopes, and the staged flag |
| `scope.cpp` | A run of a scope, and its slots |
| `staging.cpp` | The commit |
| `drain.cpp` | The drain, in two orders |
| `runtime.cpp` | The queue, `post()`, and the removal of a dying scope |
| `topo_sort.cpp` | The order of a graph. It knows nothing about cells |

## Threads

One thread, the UI thread, does all the work. A debug build asserts it.
Another thread calls `post()`, and the next `drain()` runs the function on the UI thread:

```cpp
post([=] { count += 1; });
```

## Effects

`Effect()` tracks the cells that it reads, but it keeps the captures of its first run.
If the function captures a parameter, give the parameter as a key, before the function:

```cpp
Effect(room_id, [=] { return connect(room_id); });
```

A change of the key runs the cleanup and starts the effect again. The function can return a cleanup, or nothing.

A `State` as a key compares its identity, not its value. The effect tracks the value itself.

## Destruction

- Each `State` shares the ownership of its cell. A late callback can thus write to a `State` after its component is gone.
- A scope stops its effects before it frees its slots, so a cleanup can use the result of `remember()`.
- `~Scope` removes the scope from the queue. In an active batch it writes a null, because the topological order holds positions.

## Rejected designs

- **A `std::function<void()>` parameter for effects.** It accepts a function that returns a cleanup, and drops the cleanup without an error.
- **A lock on each cell.** It makes each read slower, and it does not give an order to writes from two threads. `post()` gives an order.
