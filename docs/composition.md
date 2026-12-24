# The composition package

This document gives the reasons behind the code in `packages/composition`. The headers say what each function does.

## The model

1. A builder function declares **nodes**. A node is a description, and it is cheap.
2. The **reconciler** compares the nodes with the live **instances** from the last run.
3. It calls the **applier** to create, update, or destroy the platform objects.

Two kinds of change reach the platform:

- **Structural.** A component body reads a cell. A write runs that body again, and the reconciler compares its children.
- **Fine-grained.** A sink reads a cell. A write runs only the sink. The reconciler does not run.

## Define a node

A node type derives from `Node`. A function returns it in a `Chain`, so that a user can add modifiers:

```cpp
struct WindowNode : Node {
    std::string title;
    NodeBuilder content;
    WindowNode(std::string t, NodeBuilder c) : title(std::move(t)), content(std::move(c)) {}
    void apply(PlatformHandle target) const override { /* set the title */ }
    NodeList build_content() const override { return content_scope(content); }
    std::size_t identity_salt() const override { return content.identity(); }
};

Chain Window(std::string title, NodeBuilder content = {}) {
    return Chain{std::make_shared<WindowNode>(std::move(title), std::move(content))};
}
```

`packages/tui/src/widgets.cpp` has a full set of widgets, with modifiers.

## Capture by value

Write `[=]` for content, handlers, and effects. The content of a container runs **after** the component body returns.
A `[&]` capture of a local variable thus reads dead memory, even on the first run. A `State` is a handle, so a copy is cheap and can write.

## Give a value to a subtree

`Local<T>` gives a value to all nodes below one place, without a parameter on each component:

```cpp
Local<PaintRole> paint_role{PaintRole::Content};

ProvideLocal(paint_role, PaintRole::Background, [] { Rectangle(); });
```

An applier reads `paint_role.current()` in `create()`. The package thus needs no UI types.
A node type can also set several values at once through `Node::provided_locals()`.

A `Local` is not a cell, so a reader does not subscribe to it. A new value still arrives, because `ProvideLocal` runs its content again.

## Identity

An instance matches a node when the key and the type agree. Without a key, the order among the siblings of the same type must agree.

The type is a hash of the whole modifier chain, with the `identity_salt()` of each link:

| Node | Salt |
| --- | --- |
| A component | The place of the call in the source code, and the lambda |
| A container | The lambda of its content |
| `effect` | The lambda |

A sibling that comes or goes thus does not move the state of another component.
In a loop, all calls have the same place. Use `Keyed()` there, or the state follows the order.

### Sinks

A matched node keeps its sinks, so a new run of the parent does not write each bound value again.
A sink that captures a parameter must have it as a key: `Box() | effect(id, [=] { ... })`. A change makes the sink again.

## Order of changes

One `reconcile()` first destroys the old children that have no match, and then updates and creates the others.
An old effect thus releases its resource before a new effect takes it.

After that, `Applier::arrange()` gets the full list of children, if the list changed.
A component has no platform object, so an index from the reconciler is not enough: the true position depends on the components before it.
