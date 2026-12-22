# 0017. Layout overrides a processed dimension for max-content

Status: Accepted, 2026-12-21 (auditor).

## Context

[Decision 0010](0010-processed-dimensions-in-style.md) keeps the processed
width and height in `Style`, written by its setters only. react/yoga#2228 needs
another value for one layout pass: a flex item with a `max-content` cross size
takes the size of its content, which only layout knows. Before 0010, layout
wrote it in `Node` and recomputed it on the next visit, which it no longer does.

## Options considered

- Keep the resolved size in `LayoutResults`, so that layout never writes
  `Style`. Lost: `LayoutResults` grows from 396 to 404 bytes and `Node` from 688
  to 696, and every read of a processed dimension tests it: built and measured
  with GCC, all 45 benchmark rows cost 0.26% to 1.35% more instructions than
  with the override in `Style`. On 20,000 random trees both give the same
  layouts. Reopen if layout ever runs on a tree it must not write to.
- Pass the size as an argument. Lost: the item's own layout and its owner's
  alignment steps read it through `Node::getProcessedDimension`, so it would
  travel through most of the algorithm. Reopen with a layout core that passes
  resolved sizes down.
- Keep the override and recompute it at the start of the owner's next pass.
  Lost: between layouts the stored value would differ from the style, against
  0010, and every child visit would test for it. Reopen if the reset at the end
  of a pass shows a cost.
- Recompute processed dimensions in every layout again. Lost: it gives back the
  gain of 0010. Reopen with 0010.
- Override in `Style` and recompute before the owner's pass returns. Chosen.

## Decision

`Style::overrideProcessedDimension` writes the value for layout.
`calculateLayoutImpl` recomputes it for every `max-content` child before it
returns, when a line of that pass resolved a `max-content` cross size. The loop
that does it is out of line. Layout writes only children it owns: it clones
shared children before it lays them out.

## Consequences

- Between layouts, the stored values match the style, as 0010 requires.
- `sizeof(Style)` and `sizeof(yoga::Node)` do not change.
- A pass without a `max-content` cross size pays one test per flex line and one
  per pass.

## Confirmation

The `MaxContent` tests in `tests/YGMaxContentRootTest.cpp`: the stored values
after a layout, a relayout with a dirty sibling against a fresh tree, and two
clones laying out a shared child. Debug builds assert in layout that the stored
values match the style.
