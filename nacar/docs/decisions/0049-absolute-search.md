# 0049. A static node remembers that it holds no absolute box

Status: Accepted, 2026-12-24 (auditor).

## Context

A containing block lays its absolute boxes out itself, so each layout of it
searches the static nodes below it, however deep, for them. The search went
through every one of those nodes, also through subtrees that answered from their
cache. In a tree with `position: static` throughout, the default of CSS and of
Taffy, that is the whole tree. In the `local` workload of
[arewelayoutyet](https://github.com/marc2332/arewelayoutyet), one changed leaf
lays out 5 containers, and the search went through all 1,365 nodes. It was 40% of
the time. The bench did not show it, because its trees had `position: relative`,
the default of Yoga.

The search also copied every child that a clone shares with its source, to be
able to write the boxes it might find.

## Options considered

- **A bit in each static node: a search found nothing below.** Chosen. Every
  change that adds an absolute box already dirties the nodes above it, except
  those listed under Decision.
- **A count of the absolute boxes below each node.** Lost: each insert, removal
  and change of style would add to the count of every node above, also while a
  tree is built, and a shared child has one owner but several nodes above.
  Reopen if something needs the number.
- **A list of its absolute boxes in each containing block.** Lost: it needs
  memory in each node or a table beside the tree, and has to be updated when a
  containing block changes. The bit takes no memory. Reopen if looking at the
  marked children of a wide node shows in a measurement.
- **Dirty the node in `YGNodeSetAlwaysFormsContainingBlock`**, so that dirtying
  alone clears the bit. Lost: a host that sets the flag on a clean node would pay
  for a new layout of the path. Reopen if that setter has to show in the next
  layout by itself.
- **Mark only nodes with children.** Lost: a leaf without the bit makes the
  search read its list of children, in another cache line than its flags.

## Decision

`Node::hasNoAbsoluteBelow_` is bit 6 of the first byte of `Node`, beside
`isDirty_`. The search sets it. It is cleared when

- the node gets dirty;
- a child joins the list, because React Native rebuilds the list of a clean copy
  through `Node` and compares only the styles of the children;
- `alwaysFormsContainingBlock` changes below the node: the setter goes up.

That setter also takes away the clone numbers of the nodes above. Without it,
`YGNodeSwapChild` took a copy with such a change below for an unchanged one, left
its owner clean and the bits above it set.

A dirty node is not marked, nor is a node above it. A change below a dirty node
goes no further up, and a clone can hold a dirty copy below a clean node.

It changes no result, so it has no erratum.

## Consequences

- `Node` keeps its size: 680 bytes on 64-bit and 620 on armv7a. One bit of its
  first byte is left.
- One edit of a static tree no longer costs the size of the tree
  ([figures](../changes-from-upstream.md#the-search-for-absolute-boxes)).
- A clone calls the clone function less: a search no longer copies nodes that
  nothing changes. A node that a later layout does write is copied then.
- Swapping in a copy that has a changed containing block below it dirties the
  owner. Before, the owner could answer from an outdated cache.
- As with every change to a [shared child](../reference/layout-algorithm.md#clones-and-shared-children),
  a clone does not see `alwaysFormsContainingBlock` change in a child it shares.
- A wide static node still costs a look at each of its children per search.

## Confirmation

`tests/YGAbsoluteSearchTest.cpp` compares each mark with a direct search after
every layout, over the edits above and over random ones. The rows
`static-flat`, `static-nested` and `static-list` of the
[bench](../reference/benchmark.md) show the cost.
