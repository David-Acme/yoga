# Node storage

## What is in a node and what is outside it

[`Node`](../../../yoga/node/Node.h) holds what layout reads for every node.
Values that few nodes set live in one block of their own,
[`NodeRareData`](../../../yoga/node/NodeRareData.h), which the node points to:

| In the block                                               |
| ---------------------------------------------------------- |
| `YGNodeSetBaselineFunc`                                    |
| `YGNodeSetDirtiedFunc`                                     |
| `YGNodeSetMinContentMeasureFunc`                           |
| `YGNodeSetMinContentWidth` and `YGNodeSetMinContentHeight` |
| The [depth](depth.md) record, through a pointer of its own |

The measure function and the context stay in the node, because every text leaf
sets them. So does a 32-bit clone number, beside the node's flags in what was
padding: it tells whether a
[replaced child](measurement-cache.md#a-child-replaced-by-ygnodeswapchild) can
keep the cache.

## The block

- A new node has no block. A node without one reports no callbacks, undefined
  min-content sizes and the default depth style, after one null check.
- The first value that is not the default allocates the block. Setting a default
  on a node without a block allocates nothing.
- The block stays until the node is reset or freed, even if every value returns
  to its default.
- Layout never allocates it, except for a root without one, the first time
  `YGNodeCalculateLayout3D` is given a depth.
- `YGNodeClone`, and so the copy of a shared child, gives the copy a block of
  its own.
- A moved `Node` (C++) takes the block, so the node moved from reports the
  defaults.
- `YGNodeCopyStyle` copies the depth style and no other value of the block.

A callback is called with the node that holds it: the copy calls its own.

## Sizes

[`NodeSizeTest.cpp`](../../../tests/NodeSizeTest.cpp) pins the sizes of `Node`
and `NodeRareData` on 64-bit targets, and
[`nacar-footprint`](benchmark.md#footprint) prints them with the heap bytes of a
tree with and without callbacks.

## Adding a value

Put a value here if layout does not read it for most nodes. Give it a
value-initialised default, because that is what a node without the block
reports. Why the block exists:
[decision 0011](../decisions/0011-rare-node-data.md).
