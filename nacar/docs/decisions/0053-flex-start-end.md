# 0053. `start` and `end` in flex containers

Status: Accepted, 2026-12-24 (auditor).

## Context

Yoga takes `start` and `end` for `align-items`, `align-self`, `align-content` and
`justify-content`, and gave them a meaning only in grids. In a flex container
`justify-content` and `align-content` did not move anything for them, an item
aligned by `start` went to the end of its line, and an absolute child placed by
its static position read `start` as `flex-start`. 121 containers of the web
platform tests differed from Chrome by this alone.

## Decision

1. The two values become `flex-start` or `flex-end` where something is placed by
   them, and flex layout places only by the second pair.
2. `start` is the start edge of the container's writing mode
   ([css-align-3 §4.1](https://www.w3.org/TR/css-align-3/#positional-values)).
   `flex-start` is the edge where the flex flow starts.
3. The two differ where the flow runs against the writing mode: on the main axis
   with `row-reverse` and `column-reverse`, on the cross axis with
   `wrap-reverse`, which swaps cross-start and cross-end
   ([css-flexbox-1 §5.2](https://www.w3.org/TR/css-flexbox-1/#flex-wrap-property)).
   Right to left needs no case: it moves `start` and `flex-start` together.
4. `toFlexJustification` does it for `justify-content` and
   `toFlexCrossAlignment` for `align-content`, `align-items` and `align-self`,
   both in `Align.h`. A `switch` that places by one of these values calls them in
   its `start` and `end` cases. Items are placed in three places, which all call
   the second: cross-axis alignment, line alignment and the static position of an
   absolute child. `resolveChildAlignment` still returns the value of the style.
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
- The sites that only ask about `stretch` or `baseline` are unchanged. A place
  that positions an item by its alignment must call `toFlexCrossAlignment`.
- The library grows by 692 bytes with GCC 16.2 and 448 with Clang 23.1, measured
  at the merge. The figures of the options below are from the branch, where the
  chosen form took 356 and 560.
- No bench row rises with GCC; with Clang rows rise by at most 0.063 %.

## Options considered

- **Turn them into the flex pair where an item is placed.** Chosen: one rule in
  one function, at the three places that position an item, inside the `start` and
  `end` cases where there is a `switch`, so that no other value runs new code
  there.
- **Turn them before each `switch`.** Shorter, and the library grew by 228 bytes
  with GCC 16.2 and 552 with Clang 23.1, but Clang then tested every line and
  item: seven bench rows rose by 0.10 to 0.15 %.
- **Turn them in `resolveChildAlignment`.** No place could forget them, but the
  function is inlined into the flex basis and grid code, which only asks about
  `stretch` and `baseline`: the library grew by 2,271 bytes with GCC 16.2 and
  1,528 with Clang 23.1. Reopen if more places come to position items.
- **Give each `switch` its own rule for `start` and `end`.** Seven places compare
  these values, and several compare with `flex-start` and treat everything else
  as the end. That is how an item aligned by `start` came to sit at the end.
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
