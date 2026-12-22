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

The owner width is compared only if the style resolves a value against it. The
owner height is compared the same way. Whether the height was definite is
compared only for a node with children.

| Node                       | Full layout                                            | Measurement                                        |
| -------------------------- | ------------------------------------------------------ | -------------------------------------------------- |
| Without a measure function | The layout entry, with equal modes and available sizes | A ring entry, with equal modes and available sizes |
| With a measure function    | A compatible layout entry or ring entry                | The same                                           |

"Equal" means a difference below 0.0001 (`inexactEquals`).

"Compatible" (`canUseCachedMeasurement`) is wider. For each axis, one of these
must hold:

- the mode is the same, and the available sizes are equal after rounding to the
  pixel grid (without rounding when the point scale factor is 0);
- the request is `StretchFit`, and its size minus the margin equals the computed
  size;
- the request is `FitContent`, the entry was measured with no bound or a larger
  one, and the computed size still fits.

## A child replaced by `YGNodeSwapChild`

The parent is marked dirty unless the new child lays out as the replaced one
(`Node::laysOutAs`). A clean node put in its own place does. Another node does
when all of this holds:

- both are clean;
- both carry the same number, and it is not 0. `YGNodeClone` numbers a clean
  node and its copy, and dirtying a node takes its number away, so a new node, a
  changed one and the copy of a dirty one have none. The number has 32 bits:
  after 4,294,967,295 numbered nodes it repeats;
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
- The min-content sizes, tagged with the generation that computed them.
- The public layout of a subtree that rounding skips. It is what a new pass
  would write, see [rounding](rounding.md).

## Known limit

A reused result can differ from what a fresh layout computes, because matching
allows small differences and some values outlive the input they came from. The
[oracle](../../oracle/README.md) counts these cases. The causes found so far are
in the [root cause study](../spikes/2026-12-17-oracle-root-causes.md), and the
open work is in [plans](../plans/2026-12-21-roadmap.md).
