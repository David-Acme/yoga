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
  ([css-sizing-4 §4](https://www.w3.org/TR/css-sizing-4/#aspect-ratio)).
- A root with a `max-content` size is sized as if its owner gave no size on
  that axis.

A container that uses `max-content` in any of its sizes counts the flex bases
in points of its items when it is measured without a main size, as with the
`WebFlexBasis` experimental feature.

## Limits

- `min-*` or `max-*` set to `max-content` does not bound the box. A minimum and
  a maximum that are both `max-content` on one axis act as that size.
- The `fit-content` and `stretch` keywords are stored but not applied to these
  box sizes. The box is sized as if the property were unset.

Tests: `tests/YGMaxContentRootTest.cpp`, `tests/generated/YGMaxContentTest.cpp`.
