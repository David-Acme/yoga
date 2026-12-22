# 0020. Edges on cached layouts

Status: Accepted, 2026-12-22 (auditor).

## Context

Every visit, measure passes included, wrote a node's layout margins, borders and
paddings from the owner width of that call. A layout answered from a cache wrote
none, so it kept whatever the last visit left. Percent edges then depended on the
history of the tree, and so did what a measure or baseline callback read when it
asked for its node's edges. They could also differ, in one layout, from
the edges that placed the box: a grid of width 200 with a measured item that has
a 10% top margin put the item at 20 and reported a margin of 0.

## Decision

A layout answered from the node's cache rewrites the owner-dependent edges. A
measure pass writes them while it runs and puts the previous ones back. The
min-content probe does so for every node it probes, and a measure cache hit does
so for a node with a baseline callback. The
[layout edges reference](../reference/layout-edges.md) says which edges these
are and when they are written. No erratum is added: the old values depended on
the history of the tree.

## Consequences

- The determinism hash does not change. Positions and sizes change where a
  callback reads its node's edges and used to read stale ones.
- Reported margins and paddings also change on a tree without history, where a
  measure pass ran after the layout pass, mostly grid items with a measure
  function. The new values are the ones the layout used.
- A node with a baseline callback and owner-dependent edges can cost the nodes
  above it a cache hit.
- A subtree that the layout cache reuses within its tolerance keeps the edges of
  the reused layout.
- `position` takes no part: the parent's algorithm writes it.
- The bench margin of 0.1% is not met: a full layout of a flat tree takes about
  3% more cycles, and the other cases measured stay within the noise. It is
  accepted under [decision 0019](0019-a-fix-may-cost.md). The
  [study](../spikes/2026-12-21-cached-edge-designs.md#ways-to-lower-the-cost)
  traces the cost and lists the forms that did not lower it.

## Options considered

The figures are in the [study](../spikes/2026-12-21-cached-edge-designs.md).

- **Let the min-content probe leave what it writes on a node that a visit will
  write again.** Lost: its walk also reaches `display: contents` nodes, which no
  layout visits. Reopen if the walk stops calling their callbacks.
- **Treat logical start and end edges as owner-dependent too.** Lost: a change
  of direction already makes the node be visited, so no output differs. Reopen
  if a direction can change without a visit.
- **Write on layout visits and on some cache hits only.** Lost: other cache hits
  still leave another owner's edges. Reopen: not expected.
- **Put the owner width in the layout cache key.** Lost: it failed the bench
  margin on 35 of 46 rows. Reopen if cache keys become exact layout units.
- **Stamp the owner width of the edges in `LayoutResults`.** Lost: it grew
  `LayoutResults` by four bytes and failed 24 bench rows. Reopen: not expected.
- **Measure passes write no edges.** Lost: callbacks then read the previous
  layout's edges, which changed the layout itself. Reopen if callbacks get their
  edges as arguments.
- **Measure passes empty the owners' layout cache instead of restoring.** It was
  the cheapest. Lost: a cached row then got a new layout pass, which changes
  `hasNewLayout`. Reopen if hosts no longer depend on it.

## Confirmation

`tests/YGEdgeStampTest.cpp`, `tests/YGComputedMarginTest.cpp`,
`tests/YGWebFlexBasisHistoryTest.cpp` and the
[oracle](../../oracle/README.md).

## Sources

- The oracle's [root cause study](../spikes/2026-12-17-oracle-root-causes.md).
