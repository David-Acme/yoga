# Draft: pixel rounding from unrounded absolute edges

Status: Proposed

## Context

Yoga rounded the layout in place. The pass wrote rounded values into the fields
that layout and later passes read. A cached subtree was rounded again from
rounded values, so an edited tree could differ from a new one. A child that
shared an edge with its parent could end a pixel off
([react/yoga#2067](https://github.com/react/yoga/issues/2067)). Some half pixel
cases differ from Chromium
([react/yoga#2215](https://github.com/react/yoga/issues/2215)).

## Decision

Keep the unrounded `left`, `top`, `width` and `height`, and round from them. A
position is relative to the parent's public edge and a size runs between rounded
absolute edges. The rules are in
[the reference page](../reference/rounding.md).

`YGErrataPixelGridRoundingFeedsLayout` (bit 16) restores the earlier pass. It is
part of `YGErrataClassic` and not of the default errata.

## Consequences

- Default output changes: boxes that touch before rounding touch after it.
- 16 more bytes per node.
- [react/yoga#2054](https://github.com/react/yoga/pull/2054) stays. Unrounded
  edges cover a box rounded again from a cache, not a size whose float is more
  than the tolerance away from a whole pixel: without the check its test
  `keeps_whole_pixel_height_far_from_origin` gives 128.04 for 128.03.
- The clone callback can be called by the rounding pass, and a pass walks the
  shared subtrees below the nodes it rounds. On a clone of a 2001-node tree with
  one leaf changed, a layout takes 795 thousand instructions against 138
  thousand before (GCC, `-O3`). The same change on the tree without a clone takes
  752 thousand, and took 848 thousand before. Nothing changed: 707 against 786.
- Text layouts take 0.1 % to 4.6 % more instructions: the pass reads unrounded
  values and keeps each node's public edge, and it applies react/yoga#2054's
  check, which is about half of the worst case.

## Options considered

1. Keep the earlier pass. Lost: the results depend on history. Nothing reopens
   it, since history independence is a goal of the fork.
2. [react/yoga#2068](https://github.com/react/yoga/pull/2068) alone. Lost: it
   raised the history oracle from 14334 to 14637 flex steps, because cached
   subtrees kept rounded values. Reopen if upstream merges a version that keeps
   the unrounded layout.
3. Also truncate lengths to 1/64 px, as Chromium does. Lost on cost for a small
   gain. See [pixel snapping](../spikes/2026-12-21-pixel-snapping.md), which also
   says when to try again.
4. Also keep a box of more than 4/64 px at one pixel or more, as Chromium does.
   Lost: no gain on the browser corpus. Same study.
5. Round halves to even. Lost: much further from Chromium. Same study.
6. Derive the unrounded values instead of storing them. Lost: positions cannot
   be recomputed without running layout, and the measured size of a cached node
   can differ from its laid out size by hundreds of points. Reopen if layout
   stops measuring nodes that it does not lay out again.
7. For subtrees shared between trees: write into them (changes the other tree),
   or skip them (an edited tree differs from a new one). Both lost to cloning the
   nodes whose values change. Reopen if trees stop sharing nodes.

## Confirmation

The `YGRounding*`, `YGLayoutResultsEquality` and oracle `GridRule` tests. The Classic determinism
hash is unchanged, and the default determinism hash with
`--errata-or 65536` equals the earlier one. The history oracle baselines in
`nacar/oracle` record the lower counts.

## Sources

- [react/yoga#2067](https://github.com/react/yoga/issues/2067),
  [react/yoga#2068](https://github.com/react/yoga/pull/2068),
  [react/yoga#2215](https://github.com/react/yoga/issues/2215).
- [CSS Values 4, rounding](https://www.w3.org/TR/css-values-4/#round-func).
