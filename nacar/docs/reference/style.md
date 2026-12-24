# Style

## Cleared values

A numeric value set to `YGUndefined` is back at its default: the node lays out,
and its getter answers, as if it had never been set. That holds for every setter
of a length, a factor or an aspect ratio. Width, height and flex basis are `auto`
by default, so their setters store `auto`; every other value is undefined by
default. A new setter must keep this, and goes into the table of
[`YGClearedStyleTest.cpp`](../../../tests/YGClearedStyleTest.cpp).

A cleared edge, gutter, `flex-grow`, `flex-shrink` or flex basis leaves its
place to whatever applies without it (`all`, `horizontal`, `vertical`, `flex`).
A zero does not: it is a value, and it overrides them.

A host can notice two things. After a clear, `YGNodeStyleGetWidth`,
`YGNodeStyleGetHeight` and `YGNodeStyleGetFlexBasis` answer unit `auto`, as on a
new node, and not `undefined`. And clearing a width, height or flex basis that
is already `auto` marks nothing dirty, because the setter compares before it
writes.

A grid track is not such a value: the type given with it decides what the track
is, whatever it was before.

## Processed dimensions

### What it is

Layout reads one value per axis for the width and height of a node, the
processed dimension:

- the max dimension, when it is defined and matches the min dimension (same
  unit, values within 0.0001);
- otherwise the dimension.

[`Style`](../../../yoga/style/Style.h) stores the value for both axes and is
current as soon as a style is written. Layout reads it through
`Node::getProcessedDimension` and never computes it. A new `Style` holds `auto`
on both axes, as its dimensions do.

### Who writes it

`Style::setDimension`, `Style::setMinDimension` and `Style::setMaxDimension`.
They are the only code that writes the dimension, min and max values, and each
recomputes the processed value of its axis. Copying, moving or assigning a
`Style` carries it along.

Every other path goes through these: the C setters, `YGNodeCopyStyle`,
`Node::setStyle`, node clone and reset, and writes through the mutable
`Node::style()`. A write through `Node::style()` does not mark the node dirty.

### Override during layout

For a [`max-content`](max-content.md) size, layout replaces the processed value
of a flex item with the size it resolved
(`Style::overrideProcessedDimension`). The pass of the item's owner recomputes
it from the style before it returns (`resetProcessedDimensions`), so between
layouts the value always matches the style. The reason is in the
[decision](../decisions/0017-max-content-processed-override.md).

### Adding a writer

- Write the dimension, min and max values through the three setters.
- Code inside `Style` that stores them directly must call
  `updateProcessedDimension` for that axis before it returns.
- If the rule above starts to read another input, every writer of that input
  must update the processed value too.
- Add the new path to
  [`ProcessedDimensionsTest.cpp`](../../../tests/ProcessedDimensionsTest.cpp).
  Its checks read the stored value without a layout pass, so they also work in
  Release, where the layout asserts are compiled out.

Why the value lives in `Style`:
[decision](../decisions/0010-processed-dimensions-in-style.md).
