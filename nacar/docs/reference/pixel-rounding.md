# Pixel rounding

Layout is computed in unrounded points. After layout, one pass writes the public
`left`, `top`, `width` and `height` of each node on the pixel grid of its own
config. Layout never reads these rounded values back. The code is in
`yoga/algorithm/PixelGrid.cpp`.

## Rules

| Node | Public position | Public size |
| --- | --- | --- |
| Point scale above 0 | Its rounded absolute leading edge, relative to its parent's public edge | Distance between its rounded absolute edges |
| Text node, point scale above 0 | Its unrounded relative position, floored | The unrounded size if it is a whole number of pixels, else the ceiled trailing edge minus the floored leading edge |
| Point scale 0 | Unrounded | Unrounded |
| `display: none` and every node below it | 0 | 0 |
| `display: contents` (not the root) | 0; its children are placed from its parent's public edge | 0 |

- An edge rounds to the nearest pixel, and a half rounds up, as in Chromium. A
  value within 0.0001 of a half counts as a half.
- Two boxes of the same scale that share an unrounded edge share the public edge.
- Adding the public positions from the root down to a node gives its public
  absolute edge. With mixed scales, a relative position can be a fraction of the
  node's own pixel.
- `right`, `bottom`, margins, borders and padding are not rounded.

## Cached and cloned trees

- A node that layout answered from its cache is rounded again, from the unrounded
  values, so it gets the same result as in a new tree.
- The pass never writes into a node that another tree still shares (see
  `YGNodeClone`). If a value in a shared subtree would change, the pass clones
  the node, which calls the clone callback, and sets the has-new-layout flag on
  the clone. Checking this costs a walk over the shared subtree on each pass
  that rounds its parent.
- Changing a node's type with `YGNodeSetNodeType` marks it dirty.

## Memory

Each node keeps the unrounded `left`, `top`, `width` and `height` beside the
public ones: 16 bytes.

## Old behaviour

`YGErrataPixelGridRoundingFeedsLayout` (part of `YGErrataAll` and
`YGErrataClassic`) restores the earlier pass. See
[the decision](../decisions/draft-pixel-rounding.md).

## Differences from Chromium

Chromium also truncates every length to 1/64 px before layout, and never snaps a
box larger than 4/64 px to zero. Yoga does neither.
