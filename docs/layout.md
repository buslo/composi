# The layout package

This document gives the reasons behind the code in `packages/layout`. The headers say what each function does.

The package decides where each element goes. It does not draw, and it has no platform code.
A platform adds its own elements, such as a text, and reads the frames after `Tree::layout()`.

## The rule

1. The parent offers a size to the child.
2. The child picks its own size. The parent cannot change it.
3. The parent places the child.

An offer can be empty on one axis. The child then picks its ideal size, such as a text on one line.

## Containers

| Container | Result |
| --- | --- |
| `Row`, `Column` | The children in one direction |
| `Box` | The children on top of each other. The last one is in front |
| `LazyRow`, `LazyColumn` | The same as a `Row` and a `Column`, but they create only the children near the visible part. They need a `Scroll` from the platform. A `RevealItem` scrolls to one child |
| `Spacer` | The space that the other children of a stack leave |

A stack gives each child an equal share of the space. The least flexible child picks first, so the others get what it does not use.
It leaves the smallest sizes of the others free, so a child with a minimum does not push the stack past its space.
The spacers pick last. A text thus does not wrap next to an empty space.

## Modifiers

A layout modifier has no priority. Each one puts a new element around the element on its left, so the order is the result:

```cpp
Text("a") | Padding{8} | Background{[] { Fill(Rectangle{}, gray); }}   // the background is behind the padding too
Text("a") | Background{[] { Fill(Rectangle{}, gray); }} | Padding{8}   // the padding is outside the background
Text("a") | Padding{4} | Padding{4}                                      // 8 in total
```

A `Frame` can have limits, such as `min_width` and `max_height`. They change the offer to the child, and then the size of the frame.
A limit does not make the frame fill the space, because `kInfinity` does that:

```cpp
Text(message) | Frame{.max_width = 300}                        // as wide as the text, up to 300
Text(message) | Frame{.width = kInfinity, .max_width = 300}    // as wide as the offer, up to 300
```

A **style** modifier, such as a font or a text color, is different, because an element can have only one value.
The modifier nearest to the element wins. A modifier farther away is thus a default for all elements inside it:

```cpp
Column([] {
    Text("Title") | Font{24};   // 24
    Text("Body");               // 13
}) | Font{13};
```

A platform gets this rule from `Local`, because the innermost `ProvideLocal` wins.

## Cost

A stack measures each child up to three times. Each element caches its sizes for one layout pass, so the cost does not grow with the power of the depth.
Each pass measures the whole tree again. `pnpm benchmark` measures this in a window. On an Apple Silicon Mac, in milliseconds:

| Rows | A change of one text | A drag of a split line | A resize of the window |
| --- | --- | --- | --- |
| 100 in a `Column` | 0.3 | 0.6 | 1.2 |
| 1000 in a `Column` | 2.5 | 6.1 | 11.8 |
| 3000 in a `Column` | 7.5 | 24.6 | 45.2 |
| 100,000 in a `LazyColumn` | 0.3 | 0.6 | 0.6 |

One frame at 120 Hz has 8.3 milliseconds. Use a `LazyColumn` for more than a few hundred rows. There is thus no cache between two passes.
