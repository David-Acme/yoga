# Auto margins

## Behaviour

An auto margin takes positive free space. With no free space it is zero.

- Flex main axis: the free space of a line is split equally between the auto
  margins of its items.
- Flex cross axis: an item with an auto margin is placed by it, not by
  `align-self`. Two auto margins centre the item.
- Grid inline axis: the same rule, inside the grid area.

## Direction of `Start` and `End`

`Start` and `End` auto margins of an in-flow item map to physical sides with the
item's own `direction`. An item that sets none takes the container's. Chromium
does the same.

`Start` wins over `Left`, and `End` over `Right`. With both on one item, which
side is auto depends on that direction. Stretching, sizing and placement all
read the margins of an item with an auto margin in the same direction.

With `YGErrataFlexAutoMarginUsesContainerDirection`, part of `YGErrataClassic`,
the container's direction is used instead. On the flex main axis the margins
are then counted with the direction the container inherits and placed with the
container's own.

## Known limits

These hold with and without
`YGErrataFlexAutoMarginUsesContainerDirection`.

- Margin totals are read left to right. An item under the opposite direction
  that sets a logical and a physical margin for one side gets the wrong size.
  In a left-to-right column, a right-to-left item of width 20 with `Left: 30`
  and `Start: 5` is 0 wide. With `Left: auto`, `Right: 7` and `Start: 5` it is
  27 wide.
- Grid areas and wrapped lines place an item with no auto margin using the
  container's direction. A right-to-left item with `Start: 5` in a
  left-to-right one starts at 5, not 0.
- A wrapping flex container does not apply auto margins on the cross axis,
  except for aspect-ratio items without
  `YGErrataFlexAspectRatioOverridesCrossSize`.
- With that erratum, which is on by default, an aspect-ratio item is stretched
  even when it has an auto margin.

## Tests

- `tests/generated/YGAutoMarginDirectionTest.cpp`
- `tests/generated/YGCrossAxisAutoMarginDirectionTest.cpp`
- `tests/generated/YGGridAutoMarginDirectionTest.cpp`
- `tests/generated/YGMixedMarginAutoDirectionTest.cpp`
- `YGFlexAutoMarginErrataTest` in `tests/YGNonFiniteLayoutTest.cpp`

The decision is recorded in
[the auto-margin direction record](../decisions/draft-auto-margin-item-direction.md).
