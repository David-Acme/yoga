# 0040. An aspect ratio keeps the margin, and no size past the float range

Status: Accepted, 2026-12-22 (auditor).

## Context

A flex item with an aspect ratio moves a size from one axis to the other. Two
sizes were lost on the way.

- A stretched border-box item was measured without the margin on the axis that
  the ratio gives, and the margin was then subtracted, so the item came out
  short by it. `content-box` items did not have this error.
- A ratio near the float limits gives a size past the float range. The engine
  stored infinity, which became NaN, or a cross size of 0 that overwrote a
  definite one.

## Options considered

For the margin:

- **Keep the old size.** Lost: Chromium keeps the full size. Reopen if Chromium
  changes.
- **Add the margin with no erratum.** Lost: it changes fresh layouts, and those
  need a way back ([errata policy](0003-errata-policy.md)).

For sizes past the float range:

- **Saturate at a large limit, as browsers do.** Lost for now: a limit for input
  and derived sizes is one decision for the whole engine. Reopen with that work.
- **Treat every infinite transfer as no size.** Lost: a maximum still bounds the
  item, and CSS applies it.
- **Bound by the maximum, then treat what is still infinite as no size.** Chosen.

For the errata:

- **No bit for the float range,** as the errata policy says for a NaN that
  becomes a number. Lost: finite results change too. An item with the height 50
  in a row of 100 was 0 x 0 and is now 0 x 50.
- **One bit for each change.** Lost: both keep what a ratio transfer used to
  drop, and the errata word is small. Reopen if an application needs one old
  result without the other.
- **One bit for both.** Chosen.

## Decision

The margin is added to the transferred size of a stretched item. A transfer past
the float range is bounded by the maximum, and if it is still infinite it is no
size: the item is sized as without the ratio. A flex item with a definite cross
size keeps it.

The erratum `FlexAspectRatioTransferDropsSizes` (bit 18) restores both old
results in flex, absolute and grid layout. It is part of `Classic` and `All` and
not of the default set.

Grid follows the bit although most of its old results were NaN: the same trees
also held finite sizes, up to the largest float, and `Classic` promises them.

## Consequences

- Stretched border-box ratio items with a margin on the derived axis are larger.
- No NaN or infinity comes from these transfers unless the bit is set. `Classic`
  can still report NaN, which differs from the errata policy: the bit covers the
  NaN and the finite sizes that changed with it.
- Where Chromium clamps a huge size, the engine shows the size without the ratio.

## Confirmation

`tests/YGAspectRatioTest.cpp`, `tests/YGAspectRatioFiniteLayoutTest.cpp`, and the
Chromium fixtures `gentest/fixtures/YGAspectRatioStretchMarginTest.html` and
`gentest/fixtures/YGAspectRatioOverflowTest.html`.
[Reference](../reference/aspect-ratio.md).

A program outside the repository laid out three million random new trees with
extreme ratios, a million for each of three sets of errata. With this bit and
the one of the [`flex` shorthand](0039-web-defaults-flex-shorthand.md) set,
every tree that was finite before is the same, bit for bit.

## Sources

- [css-sizing-4, aspect-ratio](https://www.w3.org/TR/css-sizing-4/#aspect-ratio)
- The Chromium fixtures named above.
