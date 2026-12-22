# Measurement cache

What a node keeps between calls, and when it reuses it. The code is in
`yoga/node/LayoutResults.h`, `yoga/algorithm/Cache.cpp`, `Cache.h` and
`calculateLayoutInternal`.

## Entries

Each node has two stores:

- one layout entry, `cachedLayout`, written by a full layout;
- a ring of eight measurement entries, `cachedMeasurements`, written by
  measurements.

An entry holds the available width and height, the sizing mode of each, the
owner width and height, whether the height was definite, and the computed size.

When the ring is full, the next stored result of either kind resets its count
to 0. All eight entries are then dropped.

A reused layout also sets the node's margins, borders and paddings, as
[layout edges](layout-edges.md) says.

## When the whole cache is dropped

A node's cache is stale when one of these is true (`isCacheStale`):

- the node is dirty and has not been visited in this generation;
- the configuration's version changed;
- the direction inherited from the owner changed.

## Matching

Two sizes are **the same** when they are equal or both undefined.

The owner width is compared only if the style resolves a value against it. The
owner height is compared the same way. Each must be the same. Whether the height
was definite is compared only for a node with children.

| Node                       | Full layout                                            | Measurement                                        |
| -------------------------- | ------------------------------------------------------ | -------------------------------------------------- |
| Without a measure function | The layout entry, with equal modes and available sizes | A ring entry, with equal modes and available sizes |
| With a measure function    | A compatible layout entry or ring entry                | The same                                           |

For a node without a measure function, available sizes are "equal" when they
differ by less than 0.0001 (`inexactEquals`).

"Compatible" (`canUseCachedMeasurement`) means that for each axis one of these
holds:

- the mode is the same, and the available size is the same;
- the request is `StretchFit`, and its size minus the margin is within 0.0001 of
  the computed size;
- the request is `FitContent`, the entry was measured with no bound or a larger
  one, and the computed size is no more than 0.0001 above the size minus the
  margin.

The 0.0001 of the last two rules is for float residue inside one layout, such as
padding added and subtracted again. A request for 10.0100021 then meets a
computed 10.0100002, which pixel rounding would turn into 10.02. It is the
general threshold of `inexactEquals`, inherited from upstream, not a bound
derived from the residue. From 1024 up, two floats are more than 0.0001 apart,
so the tolerance covers no residue there.

With the erratum `CacheReusesNearbySizes` (bit 22, part of `Classic` and `All`):

- the first rule compares the two available sizes after rounding them to the
  pixel grid, or within 0.0001 when the point scale factor is 0, so a
  measurement taken up to a pixel away can be reused;
- the owner sizes allow less than 0.0001.

A configuration holds the comparison function that its errata select, and the
layout calls it, so these comparisons read no errata. The owner size comparison
reads them only for a style that resolves a value against the owner.

## A child replaced by `YGNodeSwapChild`

The parent is marked dirty unless the new child lays out as the replaced one
(`Node::laysOutAs`). A clean node put in its own place does. Another node does
when all of this holds:

- both are clean;
- both carry the same number, and it is not 0. `YGNodeClone` numbers a clean
  node and its copy, and dirtying a node takes its number away, so a new node, a
  changed one and the copy of a dirty one have none. The number has 32 bits:
  after 4,294,967,295 numbered nodes it repeats. Two threads may clone one node
  at once: the number is stored with release order and read with acquire order,
  so a thread that sees the other's number also sees the count behind it, and
  both copies get the same one;
- no layout of any tree has ended since the number was given. A layout can leave
  other results in a clean node: other constraints, or the pixel rounding of a
  subtree that only moved;
- both have the same node type, context, measure, min-content measure and
  baseline functions and `alwaysFormsContainingBlock`, which can be set without
  dirtying a node.

So a tree cloned child by child, as `YogaNode.cloneWithChildren` does in the Java
binding, keeps its cache. Below the new child, a changed context or function must
be followed by `YGNodeMarkDirty`, as after changing it in place. Why this
condition: [decision record](../decisions/0018-swap-child-and-the-cache.md).

## Other values kept between layouts

- `computedFlexBasis`. Dirtying the node drops it. A later layout can otherwise
  keep it (`computeFlexBasisForChild` in `FlexBasis.h`).
- The min-content sizes, tagged with the generation that computed them. The
  owner width they were computed against is compared within 0.0001.
- The public layout of a subtree that rounding skips. It is what a new pass
  would write, see [rounding](rounding.md).

## Known limit

A reused result can differ from what a fresh layout computes:

- for a node with a measure function, a `StretchFit` or `FitContent` request
  that is not the computed size but within 0.0001 of it gets the computed size;
- the two rules assume a measure function that gives the same result for any
  bound that result fits, and the same result for a size whatever the mode. One
  that does not gets the cached answer;
- a node without a measure function matches available sizes within 0.0001;
- some values outlive the input they came from.

The [oracle](../../oracle/README.md) counts these cases. The causes found so far
are in the [root cause study](../spikes/2026-12-17-oracle-root-causes.md), and
the open work is in [plans](../plans/2026-12-21-roadmap.md).
