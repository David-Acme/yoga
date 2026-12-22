# Pixel rounding

The code is in `yoga/algorithm/PixelGrid.cpp`.

## Point scale factor

`YGConfigSetPointScaleFactor` sets the number of pixels per point. It is 1 by
default, and 0 turns rounding off.

## Rules

Layout is computed in unrounded points. After layout, one pass writes the public
left, top, width and height of each node on the grid of its own config. Layout
never reads these rounded values. A fraction within 0.0001 of a whole pixel
counts as whole. A half rounds up, and so does a fraction within 0.0001 of a
half.

| Node                                              | Public position                                                               | Public size                                                                                                       |
| ------------------------------------------------- | ----------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------- |
| Point scale above 0                               | Its rounded absolute leading edge, relative to its parent's public edge       | Distance between its rounded absolute edges                                                                       |
| `Text` node, point scale above 0                  | Its unrounded relative position, rounded down                                 | The unrounded size if it is a whole number of pixels or the float nearest to one, else the far edge rounded up minus the near edge rounded down |
| Point scale 0                                     | Unrounded                                                                     | Unrounded                                                                                                         |
| `display: none`, and every node below it          | 0                                                                             | 0                                                                                                                 |
| `display: contents` (not the root)                | 0. Its children are placed from its parent's public edge                      | 0                                                                                                                 |

- Two boxes of the same scale that share an unrounded edge share the public edge.
- Adding the public positions from the root down to a node gives its public
  absolute edge. With mixed scales, a relative position can be a fraction of the
  node's own pixel.
- Right, bottom, margins, borders and padding are not rounded.
- Setting a measure function gives a node the type `Text`. Changing the type with
  `YGNodeSetNodeType` marks the node dirty.

Tests: `tests/YGRoundingMeasureFuncTest.cpp`.

`YGNodeLayoutGetRawWidth` and `YGNodeLayoutGetRawHeight` give the measured size
before rounding.

## When it runs

- After a root layout that did work, the whole tree is walked and rounded.
- When the root was answered from its cache, only the root is rounded, unless it
  moved. Then the whole tree is.

## Cloned trees

The pass never writes into a node that another tree still shares (see
`YGNodeClone`). If a value in a shared subtree would change, the pass clones the
node, which calls the clone callback, and sets the has-new-layout flag on the
clone. Checking this costs a walk over the shared subtree on each pass that
rounds its parent.

## Memory

Each node keeps the unrounded left, top, width and height beside the public
ones: 16 bytes.

## Old behaviour

The erratum `PixelGridRoundingFeedsLayout`, part of `Classic` and `All`, restores
the earlier pass. It rounds positions relative to the parent, reads its own
rounded values again for a subtree that was not laid out. See
[the decision](../decisions/draft-pixel-rounding.md).

## Differences from Chromium

Chromium also truncates every length to 1/64 px before layout, and never snaps a
box larger than 4/64 px to zero. Yoga does neither.
