# Pixel rounding

The code is in `yoga/algorithm/PixelGrid.cpp`.

## Point scale factor

`YGConfigSetPointScaleFactor` sets the number of pixels per point. The default is

1. The value 0 turns rounding off.

## Rules

A value is multiplied by the scale, rounded to a whole pixel, and divided again.
A fraction within 0.0001 of a whole pixel counts as whole. A half rounds up.

For each node:

- The position is rounded as a value relative to the parent.
- The width is the rounded absolute right edge minus the rounded absolute left
  edge. The height works the same way.
- Setting a measure function gives a node the type `Text`. A `Text` node's
  position rounds down. A size with a fraction rounds its far edge up and its near edge down, so
  that text is not cut. A size that is the float nearest to a whole pixel counts
  as whole, so a rounded size keeps its value in later layouts, also in a cached
  subtree and at large scale factors.

Tests: `tests/YGRoundingMeasureFuncTest.cpp`.

`YGNodeLayoutGetRawWidth` and `YGNodeLayoutGetRawHeight` give the size before
rounding.

## When it runs

- After a root layout that did work, the whole tree is walked and rounded.
- When the root was answered from its cache, only the root is rounded.

## Known limits

- A node that was not laid out again holds values that are already rounded. The
  walk rounds from those, so the result can differ from a fresh layout.
- The position and the size are rounded from different values (relative and
  absolute). The extended oracle pass checks that public positions and sizes
  agree with the pixel grid, and it counts many failures today. See
  [the grid rule](../../oracle/README.md#extended-pass).
