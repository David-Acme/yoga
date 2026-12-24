# `start` and `end` in flex containers

Status: Proposed, 2026-12-24.

## Context

Yoga takes `start` and `end` for `align-items`, `align-self`, `align-content` and
`justify-content`, and gave them a meaning only in grids. In a flex container
`justify-content` and `align-content` did not move anything for them, an item
aligned by `start` went to the end of its line, and an absolute child placed by
its static position read `start` as `flex-start`. 121 containers of the web
platform tests differed from Chrome by this alone.

## Decision

1. The two values become `flex-start` or `flex-end` where the value is read, and
   the rest of flex layout knows only the second pair.
2. `start` is the start edge of the container's writing mode
   ([css-align-3 §4.1](https://www.w3.org/TR/css-align-3/#positional-values)).
   `flex-start` is the edge where the flex flow starts.
3. The two differ where the flow runs against the writing mode: on the main axis
   with `row-reverse` and `column-reverse`, on the cross axis with
   `wrap-reverse`, which swaps cross-start and cross-end
   ([css-flexbox-1 §5.2](https://www.w3.org/TR/css-flexbox-1/#flex-wrap-property)).
   Right to left needs no case: it moves `start` and `flex-start` together.
4. `resolveChildAlignment` does it for `align-items` and `align-self`, so every
   place that aligns an item sees the result. `toFlexJustification` does it for
   `justify-content` and `toFlexCrossAlignment` for `align-content`, in the same
   file (`Align.h`).
5. `LegacyFlexLines` (bit 25) keeps the old answers.

Chromium does the same. In
[`flex_layout_algorithm.cc`](https://chromium.googlesource.com/chromium/src/+/refs/heads/main/third_party/blink/renderer/core/layout/flex/flex_layout_algorithm.cc),
`InitialContentPositionOffset` gives `start` offset 0 and `end` the free space
in every flow, also when the free space is negative, and gives `flex-start` and
`flex-end` the other end in a reversed one. `ResolvedAlignSelf` swaps only the
flex pair under `wrap-reverse`. `MainAxisStaticPositionEdge` and
`CrossAxisStaticPositionEdge` place an absolute child the same way.

## Consequences

- In a flex container the two values now move lines, items and the static
  position of absolute children. Grids do not change.
- An item without the two values pays nothing: the values come last in the
  enum, so the comparison that looked for `baseline` covers them.
- A container pays one comparison for `justify-content` on each line and one for
  `align-content`.

## Options considered

- **Turn them into the flex pair where they are read.** Chosen: one rule, and no
  place that aligns can forget an item's value.
- **A case in each `switch`.** Seven places compare these values, and several
  compare with `flex-start` and treat everything else as the end. That is how an
  item aligned by `start` came to sit at the end.
- **Store the resolved value in the style.** It depends on the container's
  direction and wrap, so it would change behind the getter, and a child would
  have to be rewritten when its parent turns. Reopen if reading it shows in the
  instruction counts.

## Confirmation

- `tests/YGStartEndTest.cpp`: every flex direction, wrap and writing direction
  for both values, with items that fit, that overflow and that make two lines,
  and an absolute child. The boxes are those of Chrome 159.
- The `alignment` trees of `ChromeTrees.cpp`, with Chrome's answers.

## Sources

- [CSS Box Alignment 3 §4.1](https://www.w3.org/TR/css-align-3/#positional-values):
  `start` and `end` align with the start and end edges of the alignment
  container, `flex-start` and `flex-end` with its main or cross start and end.
- [CSS Flexbox 1 §4.1](https://www.w3.org/TR/css-flexbox-1/#abspos-items): the
  static position of an absolute child is where it would be as the only item.
- [CSS Flexbox 1 §5.2](https://www.w3.org/TR/css-flexbox-1/#flex-wrap-property):
  `wrap-reverse` swaps cross-start and cross-end.
