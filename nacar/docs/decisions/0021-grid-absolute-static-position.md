# 0021. The static position of a grid's absolute child

Status: Accepted, 2026-12-22 (auditor).

## Context

css-grid-1 §9.2 places an absolutely positioned child of a grid container, on an
axis without insets, as the only item of an area whose edges are the content
edges of the container. `flex-direction` and `flex-wrap` apply to flex
containers only. When the grid is also the containing block, §9.1 uses its
padding box.

Yoga missed the rule in two ways, both on a new tree:

- The step that writes the other edges of absolute children took its axes from
  `flex-direction`, and `wrap-reverse` swapped the alignment. A grid with a
  reverse direction measured the child from the far edge, over its insets.
- A static grid placed the child in its padding box, not its content box.

It also depended on history. A grid wrote only the edges it placed, so the other
edges of an absolute child kept what an earlier right-to-left or flex layout had
written there.

One case also depended on the number of passes of a single layout. Below a static
grid with `flex-direction: row-reverse`, laid out right to left, nothing wrote
`left` of an absolute child with a horizontal inset, and every pass over its
containing block subtracted the grid's offset from it again. In tree 323 of the
determinism corpus with `YGErrataClassic` forced, the containing block of node 14
is laid out twice and its offset is 87, so `left` goes 0, -87, -174, which the
floor of a text node's position turns into -174.095 where one pass gives -87.238.

## Options considered

- Fix the history only and keep what a new tree gives. Lost: Chrome and the
  specification disagree with it. Reopen if the specification moves the static
  position.
- One bit for the direction and one for the padding. Lost: both are ways of
  missing one rule, and free bits are few. Reopen if a user needs one old
  behaviour without the other.
- Put the content box under `AbsolutePositionWithoutInsetsExcludesPadding`.
  Lost: that bit is off by default and keeps an old behaviour when on, while a
  static grid needs the content box with it off. Reopen if upstream redefines
  the bit.
- Reset the edges in the grid's own layout step. Lost: a grid's absolute child
  can be laid out by a containing block further up, through static containers,
  and `layoutAbsoluteChild` is the one place all of them pass. Reopen if grid
  layout takes over the placement of its absolute children.
- Clear the edges only with the bit off, which keeps the `Classic` hash. Lost:
  `Classic` trees would keep moving by one offset per pass. Reopen if a user
  depends on the value of a later pass.
- Both fixes in `AbsoluteLayout.cpp`, under one new bit. Chosen.

## Decision

A grid's absolute child is placed on the inline and block axes of the grid,
whatever its `flex-direction` and `flex-wrap`. Without an inset on an axis it
starts in the content box of a grid that is not its containing block, and in the
padding box of one that is. The bit `GridAbsoluteLegacyStaticPosition` (27)
keeps the old result of a new tree.

The four edges of the child are cleared before it is placed. That is the fix for
the history and for the passes, and it applies with the bit on and off.

## Consequences

- A new tree changes where a grid with a reverse `flex-direction` or
  `wrap-reverse` has an absolute child, and where a static grid with padding has
  one without an inset on some axis. `Classic` keeps the old result.
- `Classic` does not keep the value of a later pass. This joins the exceptions of
  [decision 0016](0016-classic-exceptions.md), listed in the
  [errata registry](../reference/errata.md#changes-that-classic-does-not-undo).
- 78 trees of the determinism corpus change, all grid trees (240 and up). With
  `Classic` forced only tree 323 does, and the depth hash stays.
- Errata bit 1 does not change a grid's absolute child while bit 27 is off.
- The extended oracle pass draws bit 27 besides bits 0 to 22.
- Grid lanes containers follow the same rule. They were not compared with a
  browser.
- Flex containers are unchanged. A static flex container already placed the
  child as Chrome does.

## Confirmation

`tests/YGGridAbsolutePositionTest.cpp` covers both sides of the bit, the four
combinations of bits 1 and 27, layouts after a change of direction or of
`display`, and three layouts of one tree with `Classic`, `Classic` without bit 27
and no errata. `gentest/fixtures/YGGridStaticPositionTest.html` keeps one fixture for
each shape that differs, compared with Chrome.

A comparison with Chrome 159, not kept in the repository, ran:

- 20,480 trees with the grid as containing block, over `flex-direction`,
  `flex-wrap`, `direction`, the alignment properties and the insets. The fix
  differs in none, `integrate` `27af0062` in 11,008.
- The same 20,480 trees with a static grid below the containing block: none, and
  18,432.
- 6,000 random chains of static flex, grid and `display: contents` containers
  with paddings and borders, each new and laid out again after a change of
  direction: none, and 2,406. The fix also gives the same result for both.

At the merge, 300,000 random trees gave the same bits whatever the
`flex-direction` and `flex-wrap` of their grids, where the base differed in
171,867. With bit 27 on, a new tree differed from the base in 8 of 300,000, all
through the value that grew with every pass.

## Sources

- [css-grid-1, With a Grid Container as Parent](https://drafts.csswg.org/css-grid-1/#static-position)
- [css-grid-1, With a Grid Container as Containing Block](https://drafts.csswg.org/css-grid-1/#abspos-items)
