# 0052. The grid area of an absolute child

Status: Accepted, 2026-12-24 (auditor).

Widens [0021](0021-grid-absolute-static-position.md): the bit that it added now
also keeps the grid lines of an absolute child ignored.

## Context

css-grid-1 §9.1 makes the grid area that the grid-placement properties of an
absolutely positioned child select its containing block, when the grid container
is the containing block. Yoga used the padding box whatever the lines said.
Chromium and Taffy place the child in the area. Of 534 trees that Chromium and
Taffy agree on and that Yoga missed, 104 differ only in such a child.

The change moves boxes of a new tree, so by
[0003](0003-errata-policy.md) a bit keeps the old result.

## Options considered

- A new bit. Lost: every bit of the word is taken, and a configuration that asks
  for the old place of a grid's absolute child wants all of it: the lines ignored
  and the direction of 0021. Reopen if a user needs one old behaviour without the
  other.
- No bit, as a feature that was missing. Lost: an application that set grid
  lines on an absolute child and placed it with insets from the padding box would
  move, with no way back. Reopen: no.
- Pass the area as a containing block of its own, a node that holds the edges.
  Lost: a node has no box without layout, and layout is what is being done.
- Widen `GridAbsoluteLegacyStaticPosition`, and give the layout of absolute
  children the edges of the area. Chosen.

## Decision

A grid gives its lines to the layout of the absolute descendants that it is the
containing block of. A descendant with a grid-placement property takes the area
as its containing block. `GridAbsoluteLegacyStaticPosition` (27) passes no
lines. [Grid containers](../reference/grid.md#absolute-children) has the rules.

§9.1 speaks of any absolutely positioned box whose containing block the grid
container generates, so the lines also reach a descendant below a static item,
not only a child.

The bit also covers the implicit track of a grid without items. That track was
made for no item, and it decides which lines an absolute child can select.

Two places follow Chromium where the specification is silent or says otherwise:

- A line that stands after the last track `auto-fit` left starts one gap past the
  end of the grid. The specification collapses that gutter.
- With no track left, `space-around` puts the lines at the center.

## Consequences

- A new tree changes where an absolute descendant of a grid that is its
  containing block sets a grid-placement property that selects a line the grid
  has, and where a grid or grid lanes without items took a size from its implicit
  track. Nothing else moves, and `Classic` keeps the old result.
- A child whose lines select an area, without a size, wraps its content at the
  width of the area. Any other child keeps its `max-content` width; if its lines
  select nothing it is as one without lines.
- The exact-size tolerance of Yoga's cache is now reached by such a child, as
  by the child of a column: a size one float step away may answer it. The
  `exact-answers` lane, not merged when this was written, removes that
  tolerance except with `CacheReusesNearbySizes`.
- Grid lanes pass no lines yet.
- A grid holds its two vectors of line offsets as before; it keeps the one that
  `auto-fit` built for its items, which it used to drop.
- A grid whose children are all `relative` has no box to place, so it neither
  builds the lines nor searches its subtree, which it did before. The lines hold
  copies of the layout's values: a reference to one of them would have the
  compiler keep it in memory through the whole layout, at about 120 instructions
  a grid.

## Confirmation

- `tests/generated/YGGridAbsoluteAreaTest.cpp`: 31 trees compared with Chromium.
- `tests/YGGridAbsolutePositionTest.cpp`: the bit off, on and in `Classic`, and a
  live tree against a new one after the lines, the tracks and the direction
  change.
