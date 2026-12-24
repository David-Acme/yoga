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

| Node                                     | Public position                                                         | Public size                                                                                                                                     |
| ---------------------------------------- | ----------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------- |
| Point scale above 0                      | Its rounded absolute leading edge, relative to its parent's public edge | Distance between its rounded absolute edges                                                                                                     |
| `Text` node, point scale above 0         | Its unrounded relative position, rounded down                           | The unrounded size if it is a whole number of pixels or the float nearest to one, else the far edge rounded up minus the near edge rounded down |
| Point scale 0                            | Unrounded                                                               | Unrounded                                                                                                                                       |
| `display: none`, and every node below it | 0                                                                       | 0                                                                                                                                               |
| `display: contents` (not the root)       | 0. Its children are placed from its parent's public edge                | 0                                                                                                                                               |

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

After a root layout the pass starts at the root. It visits a node and its
children, and skips a subtree whose public values cannot have changed: nothing
in it was laid out or moved between trees since it was last rounded, and the
leading edge of its root is at the same part of a pixel. So a layout rounds the
path to what changed and the siblings along it, not the whole tree.

- A row that grows by a whole number of pixels moves the rows below without
  visiting them. By a fraction of a pixel, they are visited.
- A root answered from its cache that did not move is rounded alone.
- The result is bit for bit that of a pass over the whole tree.

Some subtrees are always visited: a `Text` node with children, and every node
above a descendant that has another point scale factor.

A change that alters rounding without a layout makes the next pass visit again:

| Change                                                              | What is visited again |
| ------------------------------------------------------------------- | --------------------- |
| Point scale factor of a config that a layout has read               | Every tree, once      |
| `YGNodeSetConfig` or `YGNodeSetNodeType` on a node already laid out | Every tree, once      |
| A child that another tree may hold is removed or replaced           | Every tree, once      |
| A layout started on a node that has an owner, when it writes        | Its owners            |
| A pass with the erratum `PixelGridRoundingFeedsLayout`              | Every tree, once      |

Adding and removing children also marks the tree dirty, so it is laid out
again, and so does `YGNodeSwapChild` unless the new child is a
[clean clone](measurement-cache.md#a-child-replaced-by-ygnodeswapchild) of the
replaced one, which holds the same values. `layoutData->roundedNodes` of the
`LayoutPassEnd` event counts the nodes a pass computed.

## What an embedder can rely on

After a layout of a root, read the public position and size of a node only where
[`hasNewLayout`](layout-algorithm.md#the-new-layout-flag) is set, starting at the
root, and clear the flag. The copy made that way is the whole tree's, also where
a node moved or grew by rounding alone and nothing laid it out. A test checks
this on random trees (`tests/YGRoundingFlagTest.cpp`). It does not hold with the
erratum [`PixelGridRoundingFeedsLayout`](errata.md).

## How a skip stays exact

A node's values are computed in physical pixels counted from the whole pixel
that its parent's leading edge is in, so they depend on the unrounded layout
below the parent and on the part of a pixel the parent starts at, not on how far
from the origin it is. Each node keeps that part, as two floats that must hold
it exactly, else the node is visited again. A value that is not a number is
written as `YGUndefined`, whatever processor computed it.

## Cloned trees

The pass never writes into a node that another tree still shares (see
`YGNodeClone`). It checks a shared node without writing. If a value in it would
change, the pass clones the node, which calls the clone callback, and sets the
has-new-layout flag on the clone. A node that the pass skips keeps its flags.

A node remembers that another tree may hold it or its children: copying a node
marks the source. When the pass writes below such a node, every tree is visited
again once, since the other tree sees the write.

A new point scale factor of a configuration that no layout has read since its
[last counted change](measurement-cache.md#changed-configurations) makes no tree
visit again. The count that makes every tree visit again is shared by the
process and atomic. A config change on one thread costs a tree on another thread one full
pass, never a wrong value.

## Memory

Each node keeps the unrounded left and top beside the public ones, the part of a
pixel it was last rounded at, and a count: 20 bytes. The unrounded size is the
raw size that `YGNodeLayoutGetRawWidth` reads. A `Node` is 680 bytes on x86-64.

## Old behaviour

The erratum `PixelGridRoundingFeedsLayout`, part of `Classic` and `All`, restores
the earlier pass. It rounds positions relative to the parent, reads its own
rounded values again for a subtree that was not laid out, and visits every node
it owns on each layout. See
[the decision](../decisions/0024-pixel-rounding.md).

## Differences from Chromium

Chromium also truncates every length to 1/64 px before layout, and never snaps a
box larger than 4/64 px to zero. Yoga does neither.
