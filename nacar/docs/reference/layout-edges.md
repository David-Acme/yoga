# Layout margins, borders and paddings

`YGNodeLayoutGetMargin`, `...Border` and `...Padding` report the edges of the
node's last layout. A live tree reports what a fresh tree would, except where
the layout cache reuses a subtree for constraints that differ within its
tolerance: the edges are then those of the reused layout, like its positions.

## When they are written

An edge is owner-dependent if it is a percent margin or padding, which resolves
against the owner's width.

- A layout visit writes the edges from the style, the node's direction and the
  owner's width.
- A layout answered from the node's cache rewrites them if the style has
  owner-dependent edges. So does a measure pass answered from the cache, if the
  node also has a baseline callback.
- A measure pass that visits a node with owner-dependent edges writes them while
  it runs and puts the previous ones back when it returns.
- The min-content probe writes the direction and the edges of the node whose
  callback it is about to call, and puts the previous ones back. It changes
  neither, because its walk also reaches nodes that no layout visits, such as
  `display: contents` ones.

The other edges, logical start and end ones included, change only with the style
or the direction. Either change makes the next layout visit the node.

## What callbacks see

A measure, min-content or baseline callback that reads its node's edges gets the
edges of the pass that calls it.

A baseline callback runs after its node's measure pass, so a node that has one
keeps the edges of that pass. If they changed, the layout cache of every node
above it is emptied, and the next layout visits the node again.

## Cost

One bit in `Style`; no struct grows. A layout cache hit and a measure pass test
the bit. A measure pass of a node with owner-dependent edges copies twelve floats
twice. The min-content probe writes and restores the edges of every leaf it
probes, which is small next to the host callback that follows.

## Code

`yoga/algorithm/LayoutEdges.h`, `calculateLayoutInternal` in
`yoga/algorithm/CalculateLayout.cpp` and the min-content probe in
`yoga/algorithm/MinContent.h`. The reasons are in the
[decision](../decisions/0020-edges-on-cached-layouts.md).
