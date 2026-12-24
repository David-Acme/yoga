# 0048. A line with no clamped item skips the work of its limits

Status: Accepted, 2026-12-24 (auditor).

## Context

Where `FlexFromClampedFlexBasis` is off, an item starts to flex from its flex
base size unless its minimum or maximum already holds it on the far side of that
size ([css-flexbox-1 §9.7](https://www.w3.org/TR/css-flexbox-1/#resolve-flexible-lengths),
steps 2 to 4). The code asked that question of every item again at each place
that needs the answer: an item of a growing row with a minimum and a maximum
that change nothing had them resolved 12 times in a layout. Most lines have no
item that a limit changes, and on the PanGui tree `fit_nesting` the repeats
were a third of the instructions.

## Decision

1. Line collection already bounds each flex base size. It notes on the line
   whether any result differs (`FlexLine::hasClampedItem`).
2. On a line with no such item, no item starts frozen, each starts from its flex
   base size, and step 5 does not count the free space again. The limits are
   not resolved for any of that.
3. The first pass still sums the violations before it freezes, on every line.

## Consequences

- An item of such a line has its limits resolved 5 times, not 12, and the boxes
  are the same.
- A line with a clamped item does what it did, and pays one comparison for each
  item.
- The flag holds only while the bounds of an item resolve as they did during
  collection. A change that lets a percentage limit resolve against another size
  during the flex step must not change which items start frozen.

## Options considered

- **Also skip the sum on such a line.** Then a line has violations of one kind
  only: a growing item meets its maximum, a shrinking one its minimum. Lost: not
  so. A negative flex factor, or a percentage limit under
  `FlexItemPercentMinMaxAgainstContainerOwner`, gives such a line both kinds,
  and 18 of 200,000 random trees changed.
- **Skip the sum, and take the freezes back and sum where the other kind shows.**
  Built, with the same boxes on 2 million random trees. Lost: against point 3 it
  saved 5% on the PanGui tree `expand_with_max_constraint`, whose lines have
  violations, cost 0.2% to 0.9% on others, added 755 bytes of code with GCC and a
  second way through the pass. A line with no violation already returns right
  after the sum, so it walks its items once either way.

## Confirmation

`tests/YGFlexLineLimitsTest.cpp` fails when an unclamped line resolves its
limits again, when an item clamped by its minimum or maximum among many is
missed, and when the sum is skipped on a line with violations of both kinds.

## Sources

- [css-flexbox-1 §9.7](https://www.w3.org/TR/css-flexbox-1/#resolve-flexible-lengths)
