# Layout margins, borders and paddings

`YGNodeLayoutGetMargin`, `...Border` and `...Padding` report the edges of the
node's last layout. A live tree reports what a fresh tree would, except where
the layout cache reuses a subtree for constraints that differ within its
tolerance: the edges are then those of the reused layout, like its positions.

## When they are written

An edge is owner-dependent if it is a percent margin or padding, which resolves
against the owner's width, or a logical start or end margin, padding or border,
which resolves against the direction.

- A layout visit writes the edges from the style, the node's direction and the
  owner's width.
- A layout answered from the node's cache rewrites them if the style has
  owner-dependent edges.
- A measure pass of such a node writes them while it runs and puts the previous
  ones back when it returns. The min-content probe does the same around its
  callback.

Other edges are the same in every pass, so they need none of this.

## What callbacks see

A measure, min-content or baseline callback that reads its node's edges gets the
edges of the pass that calls it.

A baseline callback runs after its node's measure visit, so a node that has one
keeps the edges of that visit. If they changed, the layout cache of every node
above it is emptied, and the next layout visits the node again.

## Cost

One bit in `Style`; no struct grows. A layout cache hit and a measure pass test
the bit. A measure pass of a node with owner-dependent edges copies twelve
floats twice.

## Code

`yoga/algorithm/LayoutEdges.h`, `calculateLayoutInternal` in
`yoga/algorithm/CalculateLayout.cpp` and the min-content probe in
`yoga/algorithm/MinContent.h`. The reasons are in the
[decision](../decisions/draft-cached-layout-edges.md).
