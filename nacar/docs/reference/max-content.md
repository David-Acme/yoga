# `max-content` sizes

`width`, `height` and `flex-basis` accept `max-content`.

- The box takes the size of its content. The container does not limit it or
  stretch it ([css-sizing-3 §3.2](https://www.w3.org/TR/css-sizing-3/#sizing-values)).
- `flex-basis: max-content` is the max-content main size, whatever the item's
  `width` or `height`.
- Percentages of the children resolve against the width the box gets.
- An absolute box with a `max-content` width ignores its left and right insets
  for sizing. The same holds for height, top and bottom.
- With an aspect ratio, the ratio transfers one side to the other
  ([css-sizing-4 §4](https://www.w3.org/TR/css-sizing-4/#aspect-ratio)). A
  [size past the float range](aspect-ratio.md#sizes-past-the-float-range) is
  not taken.
- A root with a `max-content` size is sized as if its owner gave no size on
  that axis.

A container whose flex basis, width or height is `max-content`, or which has it
as both the minimum and the maximum of one axis, counts the flex bases in points
of its items when it is measured without a main size, as with the
`WebFlexBasis` experimental feature.

## Limits

- A `min-*` or `max-*` set to `max-content` on its own changes nothing. Chromium
  applies it: a minimum widens a narrower box and a maximum narrows a wider one.
  The disabled `*_with_point_flex_basis` cases in
  `tests/generated/YGMaxContentTest.cpp` record what Chromium does. A minimum and
  a maximum that are both `max-content` on one axis act as that size.
- The `fit-content` and `stretch` keywords are stored but not applied to these
  box sizes. The box is sized as if the property were unset.

Tests: `tests/YGMaxContentRootTest.cpp`, `tests/generated/YGMaxContentTest.cpp`.
