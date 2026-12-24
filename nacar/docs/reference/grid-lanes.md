# Grid lanes

`display: grid-lanes` is behind the `GridLanes` experimental feature.

## Sizing the tracks

The tracks are sized before the items are placed, so an item without a position
counts in every track it could take (css-grid-3 §3.4). The engine leaves such an
item out when another one covers it: the same span, the same margins and as much
or more of each contribution. The sizes are the same. An item alone of its span,
or with a single place, counts as before. The engine follows up to 8 items that cover
none of the others, and measures an item only for what some track takes from it
([decision](../decisions/draft-lanes-covered-items.md)).

## Alignment in the stacking axis

The stacking axis is the one along which items pile up in their tracks. An
item's alignment space is its margin box plus the free space after it:

- up to the next item in each of its tracks, less the gap;
- for the last item of a track, up to the end of the container's content box
  when that size is definite, and otherwise up to the end of the longest track.

`center` and `end` move the item into that space. Auto margins take the space
first. `align-self` applies when the tracks are columns, and `justify-self` or
`justify-items` when they are rows. `stretch` leaves the item at the start.

For the last item of a track in a definite container, the draft specification
says the longest track. This engine follows Chrome and the
`grid-lanes/alignment` web-platform-tests instead.

A grid lanes container without children has the size of its tracks.

Tests: `tests/generated/YGGridLanesTest.cpp` and
`tests/grid/GridGrowthTest.cpp`.
