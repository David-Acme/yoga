# Aspect ratio

Behaviour of `aspect-ratio` where the engine differs from upstream Yoga.

## Which box the ratio applies to

The default errata set includes `FlexAspectRatioUsesBorderBox`, so a flex item
transfers its ratio through the border box for both `box-sizing` values. With
that bit clear, a `content-box` item transfers through its content box.

## Stretched items

A flex item that is stretched on its cross axis takes its other size from the
ratio. The margin on that size is not taken out of it. A 400 x 200 row with a
stretched, non-shrinking item of ratio 2 and 10px side margins gives the item
400 x 200, as Chromium does.

## Sizes past the float range

A size derived through a ratio can pass the float range. Such a size is bounded
by the matching maximum size if there is one, and the margin is added after
that. If it is still infinite, it is no size: the axis is sized by stretching or
by its content, as without the ratio. A flex item with a definite cross size
keeps it when the transfer from that size passes the float range. A cross size
that is itself infinite, such as a percentage that overflows, is not kept: the
ratio replaces it.

This holds for flex items, absolutely positioned items, min-content and
[`max-content`](max-content.md) sizes, and the limits that a minimum or maximum
transfers. Grid and grid lanes never apply an infinite size.

The engine does not saturate huge sizes as browsers do. Chromium clamps them to
about 33554432px, so it shows a very large box where the engine shows the size
without the ratio.

## Old behaviour

The erratum `FlexAspectRatioTransferDropsSizes`
([registry](errata.md)), which `Classic` and `All` have, keeps both older
results:

- A stretched border-box item loses its margin from the size the ratio gives,
  380 x 190 in the example above.
- A transfer past the float range is kept in flex and absolute layout: a
  definite cross size can drop to 0, and layout can report NaN or infinity.
  Grid does not follow the erratum.

The reasons are in
[the decision](../decisions/draft-aspect-ratio-transfer-sizes.md). Tests:
`tests/YGAspectRatioTest.cpp`, `tests/YGAspectRatioFiniteLayoutTest.cpp`,
`tests/generated/YGAspectRatioStretchMarginTest.cpp` and
`tests/generated/YGAspectRatioOverflowTest.cpp`.
