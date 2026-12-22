# 0023. Grid places its items by `order`

Status: Accepted, 2026-12-22 (auditor).

## Context

CSS applies `order` to grid items: it changes their auto-placement and their
painting order
([css-grid-1 §6.3](https://www.w3.org/TR/css-grid-1/#order-property)). Grid lanes
places each item in order-modified document order
([css-grid-3](https://www.w3.org/TR/css-grid-3/)). Chrome 159 and Firefox 159 do
so for grid. The engine walked the children in document order, so a host that sets
`order` got it in a flex container and silently not in a grid.

## Decision

The two walks that choose a place for an item read the children through
`OrderedChildren`: grid auto-placement and grid lanes placement. The erratum
`GridIgnoresOrder` (bit 29) gives them document order again
([policy](0003-errata-policy.md)).

No other walk changes. Track sizing and alignment run after placement and give the
same result in any order. An absolute child takes no place; `order` only affects
its painting, which is the host's work. Layout results and `hasNewLayout` belong
to each node, whatever the order of the walk.

## Consequences

- A tree with `order` on grid items lays out differently. `Classic` keeps the old
  result.
- A grid without `order` allocates nothing more. Up to 16 children out of `order`
  allocate nothing more either ([decision 0007](0007-no-allocations-per-layout.md)).
  With `display: contents` children both walks take one copy of the list.
- Grid lanes reads its items' lines in a function that is never inlined, so the
  ordered view is not on the stack while the items are laid out.
- The host paints in order-modified document order. The engine does not report it.
- The erratum changes placement only. The baseline of a grid container already
  followed `order` and still does.

## Options considered

- **Sort the list of placed items.** Lost: the areas are already chosen when the
  list exists, so sorting it changes no result. Reopen: not expected.
- **Keep the child list of a node sorted by `order`.** Lost: it changes what the
  child indexes of the public API mean, and a clone shares the list. Reopen: not
  expected.
- **Store the sorted list on the node.** Lost: it grows every node and needs
  invalidating, and sorting up to 16 children allocates nothing already. Reopen if
  a profile shows the sort.
- **No erratum.** Lost: the layout of a fresh tree changes, and
  [decision 0003](0003-errata-policy.md) asks for a bit.

## Confirmation

`tests/generated/YGGridOrderTest.cpp` compares with Chrome.
`tests/YGGridOrderHistoryTest.cpp` compares a changed tree with a fresh one and
covers the erratum. `tests/YGAllocationTest.cpp` pins the allocations.

## Sources

- [css-grid-1 §6.3](https://www.w3.org/TR/css-grid-1/#order-property) and
  [§8.5](https://www.w3.org/TR/css-grid-1/#auto-placement-algo).
- [css-grid-3](https://www.w3.org/TR/css-grid-3/), grid lanes placement.
- [css-display-4 §3](https://www.w3.org/TR/css-display-4/#order-modified-document-order).
