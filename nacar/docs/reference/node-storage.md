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

The measure function and the context stay in the node, because every text leaf
sets them.

## The block

- A new node has no block. A node without one reports no callbacks and undefined
  min-content sizes, after one null check.
- The first value that is not the default allocates the block. Setting a default
  on a node without a block allocates nothing.
- The block stays until the node is reset or freed, even if every value returns
  to its default.
- Layout never allocates it.
- `YGNodeClone`, and so the copy of a shared child, gives the copy a block of
  its own.
- A moved `Node` (C++) takes the block, so the node moved from reports the
  defaults.
- `YGNodeCopyStyle` copies no value of the block.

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
