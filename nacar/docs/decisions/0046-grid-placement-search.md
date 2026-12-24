# 0046. Grid placement skips what a search cannot find

Status: Accepted, 2026-12-23 (auditor).

## Context

Auto-placement gives each grid item the first free place after the cursor, and
`dense` packing the first free place of the grid
([css-grid-1 §8.5](https://www.w3.org/TR/css-grid-1/#auto-placement-algo)). To
know whether a place is free, the search compared it with every area already
placed. So the cost of a grid grew with the square of its items, and with
`dense`, where each search tried every occupied place again, with the cube: a
grid of 1,000 items took 1,187 million instructions. Upstream does the same. The
benchmark compares a change with its base, and both had the cost. It had no
scenario with `dense` packing.

The algorithm also resolved the four lines of each child up to four times in
each of five walks.

## Decision

The places found do not change. Four things are not searched again:

1. **Areas above the search.** In sparse packing the cursor never goes back to an
   earlier row, so an area that ends at or before the cursor's row is out of
   reach for good. The areas within reach are linked through the list of placed
   items, and a search unlinks the others when it meets them.
2. **Places that `dense` packing already found occupied.** Areas are only ever
   added. So an item cannot fit before the place found by an earlier item of the
   same kind (locked to columns, or free) that needs no more room. A search starts
   at the furthest of those places. It reads them from the last placed item back
   to the last one that needs the same room, which started after all of those
   before it.
3. **Areas above a `dense` search**, as in point 1, when no later search can start
   earlier: every item left is free, and none needs less room in either axis.
4. **Items locked to the same row.** In sparse packing an item of one row starts
   after the ones placed before it in that row. So it is compared only with the
   items that have both positions, until an item locked to a row takes several.
   Otherwise a search passes over all the areas until a pass meets none, and does
   not start again at each area it meets.

One walk resolves and classifies the children. Steps 2 and 4 of the algorithm
walk them again only if they have an item to place.

## Consequences

- Instructions of one layout of a grid with four columns, GCC release build.
  "Mixed" has a 2 × 2 item in every five:

  | Items  | Sparse          | Dense                 | Dense, mixed          |
  | ------ | --------------- | --------------------- | --------------------- |
  | 200    | 1.42 M → 0.93 M | 11.0 M → 0.95 M       | 12.1 M → 0.98 M       |
  | 1,000  | 12.7 M → 4.6 M  | 1,187 M → 4.7 M       | 1,325 M → 4.8 M       |
  | 10,000 | 756 M → 45.8 M  | not measured → 46.8 M | not measured → 48.4 M |

  With 1,000 items locked to rows, 8.6 M → 4.5 M, and to columns, 9.0 M → 4.5 M.
  In `dense` packing, 13.8 M → 11.5 M and 343 M → 11.1 M.

- The benchmark scenarios with grids take 11% to 79% fewer instructions, and
  `grid-dense` with 2,000 nodes 10,502 M → 11.1 M.
- A placed item takes 32 bytes and not 24, in a list that lives during the
  placement. There is no new allocation.
- Still quadratic, with a small factor: `dense` packing of items locked to a row
  or to a column, sparse packing of items locked to a row that take several, and
  `dense` packing of free items when a smaller one can still follow. Each such
  item is compared with every area once or twice.

## Options considered

- **A matrix of cells**, or intervals for each track as
  [Taffy](https://github.com/DioxusLabs/taffy/blob/main/src/compute/grid/types/cell_occupancy.rs)
  keeps. A test costs the tracks it covers. Lost: it allocates for each track, and
  one item with a large span or a far line makes it large.
- **A sorted list of placed items and a heap of those that cross the current
  line**, as
  [Chromium](https://chromium.googlesource.com/chromium/src/+/refs/heads/main/third_party/blink/renderer/core/layout/grid/grid_placement.cc)
  does. Lost: the heap allocates, and `dense` packing starts again from the first
  item for each one, which point 2 avoids.
- **Separate lists** for the resolved children, the areas within reach and the
  places found by each size. Built first, and 3.7% fewer instructions for 200
  items than the linked list. Lost: up to three more allocations for each grid
  layout, against [decision 0007](0007-no-allocations-per-layout.md).
- **Skip only the first areas of the list that are out of reach.** Less code.
  Lost: one item placed far down, or a side bar over all the rows, keeps every
  area after it within reach.
- **A starting place for `dense` items locked to a row**, as for the other two
  kinds. Built. Lost: with a few items in each row, finding it cost more than the
  passes it saved.
- **Link the areas from the first step of the algorithm.** Built. Lost: following
  links costs more than reading the list in order, and 1,000 items locked to rows
  took 28% more instructions than before.

Reopen if a grid of one of the quadratic kinds shows in a profile.

## Confirmation

`GridAutoplacementTest.searches_find_what_a_track_by_track_one_finds` compares
4,000 random grids with an implementation that tries one track after another. The
benchmark scenarios `grid-dense` fail on a rise.

Once, for this change: 2 million random grids with 27 million items got the same
places, in the same order, as before. The tests of `AutoPlacementTest.cpp` found
all of 24 errors seeded in the code, 18 of them only with the comparison above.

## Sources

- `yoga/algorithm/grid/AutoPlacement.cpp`.
