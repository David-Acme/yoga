# Auto margins follow the item's direction

Status: Proposed

## Context

Yoga mapped `Start` and `End` auto margins of an item with the container's
direction. Chromium uses the item's. The two differ when an item sets a
`direction` opposite to its container's. Because `Start` wins over `Left`, the
direction also decides whether a side is auto at all, so it decides whether an
item is stretched. The flex main axis also counted the
margins with one direction and placed them with another, so a line could divide
free space by zero.

## Options considered

1. Keep the container's direction. Lost: it does not match Chromium. It would
   be reopened if browsers changed this mapping.
2. Only guard the division. Lost: the count and the placement would still
   disagree, and the layout would still not match Chromium. It would be
   reopened only if option 4 could not be kept.
3. Change the behaviour with no erratum. Lost:
   [the errata policy](0003-errata-policy.md) keeps the old result of a fix that
   changes fresh output. It would be reopened if that policy changed.
4. Use the item's direction, with an erratum for the old behaviour. Chosen.

## Decision

`Start` and `End` auto margins of an in-flow item map with the item's own
direction on the flex main axis, the flex cross axis and the grid inline axis.
Every test for an auto margin on an axis reads the margins that way. An item
with an auto margin is placed with margins read the same way.
`YGErrataFlexAutoMarginUsesContainerDirection` (bit 21) restores the old
mapping. It is part of `YGErrataClassic` and not of the default errata.

`Style` records whether any margin edge is auto. Only such an item looks up its
direction.

## Consequences

- The default output changes for items with an auto margin and a `Start` or
  `End` margin, where the item's direction differs from the container's or the
  container's from its owner's.
- Items without an auto margin do not do the lookup. With Clang no benchmark
  scenario runs more instructions than `e98df37d`. With GCC nested trees run up
  to 0.8% more, over the limit of
  [decision 0006](0006-instruction-counts-as-the-performance-gate.md); their
  cycles over 40 link orders show no rise beyond the error.
- The cross-axis offset lives in `FlexLine.cpp`, outside
  `calculateLayoutImpl`. See
  [the cost experiment](../spikes/2026-12-21-auto-margin-cost.md).
- Margin totals still read edges left to right. Resolving each item's margins
  once, in its own direction, would remove that. See the known limits in
  [the reference page](../reference/auto-margins.md).

## Confirmation

The Chromium fixtures `YG*AutoMarginDirectionTest.html`,
`YGMixedMarginAutoDirectionTest.html` and the
`YGFlexAutoMarginErrataTest` cases. The Classic determinism hash is unchanged.

## Sources

- [CSS Flexbox, auto margins](https://www.w3.org/TR/css-flexbox-1/#auto-margins)
- [CSS Grid, auto margins](https://www.w3.org/TR/css-grid-1/#auto-margins)
- [CSS Logical Properties](https://www.w3.org/TR/css-logical-1/)
- Chromium layouts, recorded in the fixtures named above.
