# Errata registry

An erratum is a configuration bit that keeps an old behaviour. The source is the
`Errata` list in [`enums.py`](../../../enums.py), which generates the enums of
every language. The policy for new bits is
[decision 0003](../decisions/0003-errata-policy.md). To add one, follow the
[guide](../guides/add-an-errata-bit.md).

## Bits

Bits 0 to 12 come from upstream. The fork adds bits 13
([decision](../decisions/0039-web-defaults-flex-shorthand.md)), 16
([decision](../decisions/0024-pixel-rounding.md)), 17
([decision](../decisions/0028-minimum-wins-over-maximum.md)), 18
([decision](../decisions/0040-aspect-ratio-transfer-sizes.md)), 21
([decision](../decisions/0027-auto-margin-item-direction.md)), 22
([decision](../decisions/0022-cache-exact-sizes.md)), 24
([decision](../decisions/0026-flex-basis-from-the-request.md)), 27
([decision](../decisions/0021-grid-absolute-static-position.md)) and 29
([decision](../decisions/0023-order-on-grid-items.md)). "Default" means a new
configuration has the bit on (`yoga/config/Config.h`).

| Bit | Name                                           | Default | With the bit on                                                                                                                              |
| --- | ---------------------------------------------- | ------- | -------------------------------------------------------------------------------------------------------------------------------------------- |
| 0   | `StretchFlexBasis`                             | no      | The main-axis flex basis stretches without `flexGrow`                                                                                        |
| 1   | `AbsolutePositionWithoutInsetsExcludesPadding` | no      | An absolute child without insets starts at the parent's padding edge, not its content edge                                                   |
| 2   | `AbsolutePercentAgainstInnerSize`              | no      | An absolute child resolves percentages against the inner size                                                                                |
| 3   | `MinSizeUndefinedInsteadOfAuto`                | yes     | No automatic minimum size                                                                                                                    |
| 4   | `FlexFirstPassUsesRunningTotals`               | yes     | The first flex pass uses totals that shrink as items freeze                                                                                  |
| 5   | `FitContentRowKeepsMaxContentWidth`            | yes     | A content-sized row keeps its max-content width and overflows                                                                                |
| 6   | `PercentHeightAgainstIndefiniteOwner`          | yes     | A percentage height resolves against an indefinite owner height                                                                              |
| 7   | `FlexItemPercentMinMaxAgainstContainerOwner`   | yes     | An item's percentage min and max resolve against the container's owner                                                                       |
| 8   | `FlexFromClampedFlexBasis`                     | yes     | Items flex from the basis clamped by min and max                                                                                             |
| 9   | `ContentSizedPercentWidthUnresolved`           | yes     | Percentages in a content-sized box stay unresolved                                                                                           |
| 10  | `FlexAspectRatioUsesBorderBox`                 | yes     | A flex item's aspect ratio uses the border box                                                                                               |
| 11  | `FlexAspectRatioOverridesCrossSize`            | yes     | A flex item's aspect ratio overrides its cross size                                                                                          |
| 12  | `FlexFactorSumBelowOneIgnored`                 | yes     | A line's total grow factor is at least 1                                                                                                     |
| 13  | `FlexShorthandAutoBasisUnderWebDefaults`       | no      | Under web defaults, [`flex`](flex-shorthand.md) without a basis gives `auto`, not `0%`                                                       |
| 16  | `PixelGridRoundingFeedsLayout`                 | no      | The earlier pixel rounding, see [rounding](rounding.md#old-behaviour)                                                                        |
| 17  | `MaxDimensionOverridesMinDimension`            | no      | A [maximum below the minimum](layout-algorithm.md#size-limits) can still limit the size                                                      |
| 18  | `FlexAspectRatioTransferDropsSizes`            | no      | An [aspect ratio](aspect-ratio.md#old-behaviour) drops the margin of a stretched border-box item and keeps a size past the float range       |
| 21  | `FlexAutoMarginUsesContainerDirection`         | no      | [Auto margins](auto-margins.md) map `Start` and `End` with the container's direction                                                         |
| 22  | `CacheReusesNearbySizes`                       | no      | A cached result is reused for [nearby sizes, and past item limits and moved measurements](measurement-cache.md#under-cachereusesnearbysizes) |
| 24  | `FlexBasisKeptBetweenPasses`                   | no      | A container keeps the [flex basis](percentage-flex-basis.md) a pass stored                                                                   |
| 25  | `LegacyFlexLines`                              | no      | In flex, [`start` and `end`](layout-algorithm.md#start-and-end) do nothing for `*-content`, and put items at the line end                    |
| 27  | `GridAbsoluteLegacyStaticPosition`             | no      | A grid's absolute child ignores its grid lines, follows `flex-direction` and `flex-wrap`, and a static grid places it in its padding box.    |
| 29  | `GridIgnoresOrder`                             | no      | Grid and grid lanes place their items in document order, not by `order`                                                                      |

The exact wording of each bit is the comment in `enums.py`.

Bit 27 also covers the implicit column of an empty grid or grid lanes. A
container with `grid-auto-columns: 20px` and no items, sized to its content, was
20 wide and is now 0, as in Chromium; the bit keeps the 20.

## Presets

| Preset    | Value        | Meaning                                |
| --------- | ------------ | -------------------------------------- |
| `None`    | 0            | Every bit off                          |
| `Classic` | `0x7FFFFFFE` | Every bit on except `StretchFlexBasis` |
| `All`     | `0x7FFFFFFF` | Every bit on                           |

A new bit below 31 is part of `Classic` and `All` without any edit.

## Changes that Classic does not undo

`Classic` keeps the legacy geometry of stable features
([decision 0016](../decisions/0016-classic-exceptions.md)). It does not undo:

- the alignment of grid lanes items, an experimental feature
  ([react/yoga#2136](https://github.com/react/yoga/pull/2136));
- [`max-content`](max-content.md) sizes, which layout ignored before
  ([react/yoga#2228](https://github.com/react/yoga/pull/2228));
- a value that grew with every pass: below a static grid with
  `flex-direction: row-reverse`, right to left, an absolute child with a
  horizontal inset had the grid's offset subtracted again in each pass, with bit
  27 on ([decision](../decisions/0021-grid-absolute-static-position.md)). It now
  has the value of one pass;
- a percentage padding or margin in the floor of a fit-content wrapping row,
  with the experimental `WebFlexBasis`, which now counts as zero
  ([decision](../decisions/0041-min-content-percentages.md)).

## Effect on the cache

A change of a configuration's errata
[shows in the next layout](measurement-cache.md#changed-configurations) of every
tree with a node of it. Moving a node to a configuration with other errata marks
it dirty.
