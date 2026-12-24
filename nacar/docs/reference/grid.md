# Grid containers

What `display: grid` does, where it needs saying. The size limits, the growth
law and the errata have their own pages: [layout algorithm](layout-algorithm.md),
[depth](depth.md) and [errata](errata.md). Grid lanes are in
[grid lanes](grid-lanes.md).

## Absolute children

An absolutely positioned child takes no part in placement or in track sizing.

### Containing block

When the grid container is the containing block, the grid lines of the child
select a grid area, and that area is its containing block (css-grid-1 §9.1).
This holds for every absolute descendant that the grid is the containing block
of, also one below a static item. Its insets, percentages, margins and size are
measured against the area.

| What the properties give                    | Edge of the area                              |
| ------------------------------------------- | --------------------------------------------- |
| A line of the implicit grid                 | That line, without the gap beside it          |
| `auto`                                      | The padding edge                              |
| A line that the implicit grid does not have | The padding edge, and no track is made for it |
| A span beside `auto`, or two spans          | The padding edge at both ends                 |

- `grid-area`, negative numbers, spans beside a number and two equal or
  reversed lines resolve as for an item in flow (§8.3.1). A name that no area
  has names the first implicit line after the explicit grid.
- When no line that the properties give exists, the child is as one without
  grid-placement properties.
- Without any grid-placement property, the containing block is the padding box.
- Lines count the tracks that `repeat(auto-fit, ...)` collapsed. A line after
  the last track that is left starts one gap past the end of the grid, as
  Chromium places it. With no track left, `justify-content` and
  `align-content` place the lines: `space-around` at the center.
- An area whose end is before its start, as from a line that overflows the
  padding box beside `auto`, is empty and stays at its start.
- Without a size and without both insets on the inline axis, a child with grid
  lines takes the width of its content, no wider than the area. A child without
  grid lines takes its `max-content` width, as upstream does.
- On an axis without insets the area aligns the child by `justify-self` and
  `align-self`. A descendant that is not a child of the grid starts where its
  own parent places it.

When the grid is not the containing block, the lines select nothing, and a child
without insets starts in the grid's content box (§9.2).

The `GridAbsoluteLegacyStaticPosition` erratum ignores the lines.

A grid or grid lanes without items in flow, empty or with only absolute or
`display: none` children, has no implicit track: its lines are those of the
explicit grid, and `grid-auto-columns` and `grid-auto-rows` add no size. The
same erratum keeps the one track of before.

`display: grid-lanes` does not yet select an area for an absolute child: its
containing block is the padding box.

### Where Chromium differs

These are not about grid lines, and hold for an absolute child of any
container:

- With both insets of an axis given, `justify-self` and `align-self` do not
  apply: an `auto` size stretches between the insets, and a given size stays at
  the start one.
- An `auto` size can go below the width of the content when the containing
  block is smaller than it.

And one about the grid itself: without explicit tracks, the implicit grid here
reaches the line where the explicit grid is. Chromium ends it at the last item
when all of them are before that line; Firefox keeps those tracks, as the
specification and this engine do.
