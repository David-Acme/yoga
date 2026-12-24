# Draft. A grid search meets only the areas within its reach

Status: Proposed. Replaces points 1 to 3 of
[decision 0046](0046-grid-placement-search.md) and the last sentence of point 4.
The rest of that record holds.

## Context

[Decision 0046](0046-grid-placement-search.md) dropped the areas above a search.
It left these grids quadratic, and said to reopen it if one showed in a profile.
A survey of shapes with many items
([study](../spikes/2026-12-23-growth-with-size.md)) found them in interfaces:

- A grid with many columns, such as a table or a timeline of a year. The areas of
  the current row all stayed in reach, so each item of a row met those before it.
- `dense` packing where no item needs only one cell. Areas left the list only
  when every later item needed at least as much room as this one.
- `dense` packing of items locked to columns.
- Cells that give only their row beside one item of several rows. From that item
  on, each cell met every area.

## Decision

1. **The areas within reach are linked in the order of their rows**, not in the
   order they were placed. A search ends at the first area that starts below it.
   The areas placed before the first search are linked in one pass if they are
   already in order, and otherwise by merging lists of 1, 2, 4... of them, which
   needs no memory.
2. **An area leaves the list when every cell of it is before the place where any
   later search can start.** In sparse packing that place is the end of the last
   item, in its row, so an area also leaves by its column.
3. **`dense` packing follows up to 16 kinds of item**, a kind being the columns an
   item is locked to, or its column span, and its row span. For each kind it
   keeps how many are left and where the next search starts: after the last item
   that needed no more room, which is in the way itself. The earliest of those
   places is the one of point 2. A kind with no items left does not count.
4. **A sparse item of one row, locked to it, meets the items that have both
   positions and those locked to a row that take several**, which are linked to
   each other.

The places found do not change.

## Consequences

- Instructions for each item of a whole first layout, GCC 16, before and after:

  | Grid                                            |  Before |  After |
  | ----------------------------------------------- | ------: | -----: |
  | table, 20 rows of 4 columns                     |   3,517 |  3,397 |
  | table, 20 rows of 12                            |   3,502 |  3,309 |
  | table, 20 rows of 50                            |   3,810 |  3,275 |
  | table, 20 rows of 100                           |   4,254 |  3,269 |
  | table, 20 rows of 365                           |   6,635 |  3,265 |
  | table, 20 rows of 1,000                         |  12,349 |  3,264 |
  | table with a cell of two rows in ten, 1,000     |  13,800 |  6,379 |
  | `dense` gallery, 1,000 items in 12, none of one |  11,280 |  4,811 |
  | `dense`, 2,000 items locked in 1,440 columns    | 105,825 | 14,442 |
  | 1,000 cells locked to rows beside a tall item   |   9,390 |  4,564 |

- Still quadratic, all in `dense` packing:
  - items locked to a row;
  - more than 16 kinds of item. The column that an item is locked to is part of
    its kind, so 2,000 items locked to 24 columns take 13,763 instructions each
    (17,131 before), and in 7 columns with three heights 19,101 (17,740 before);
  - a kind that fits in less room than the others and comes only after many of
    them. Until its first item is placed, any free cell above may be its place,
    so no area can leave the list. With three small items after 200 or 2,000 of
    two by two cells, one item runs 7,758 and 32,955 instructions, and 5,084 and
    5,082 when the small ones come first.
- A placed item still takes 32 bytes, and there is no new allocation. The kinds
  take 408 bytes of the stack.

## Options considered

- **The options of [decision 0046](0046-grid-placement-search.md)**, for the
  reasons given there: a matrix of cells, intervals for each track, a heap.
- **Items locked to a row through the same list, with the grid turned.** Built.
  Lost: the place before which no search starts is one for all the rows, so a
  table written row by row, linear today, became quadratic.
- **Test each area that a search meets for being passed**, where now the passed
  ones leave the list once, when the limit moves. Lost: 57 more instructions for
  each item.
- **A first area for each kind of item**, so that a late small item does not make
  the others walk the whole list. Not built. Lost: an area that leaves the list
  would leave those links pointing at it, the fault that stopped the option of the
  turned grid, for a shape that costs 0.1 ms more at 200 items.
- **Compare two places as one 64-bit number.** Lost: 3% more instructions for a
  gallery of 2,000 items with GCC.
- **Try the kind of the last item before the others.** Lost: it saved 7
  instructions for each item in two shapes and cost 9 in a third.
- **Sort the first areas with a recursive merge.** Lost: GCC compiles the function
  into itself, 2,558 bytes.

Reopen if one of the shapes that are still quadratic shows in a profile.

## Confirmation

`GridAutoplacementTest.searches_find_what_a_track_by_track_one_finds` compares
3,000 random grids, one in eight of them large, with an implementation that tries
one track after another. `tests/grid/GridGrowthTest.cpp` fails if the cost of one
item grows with the number of items in one row of many columns, in cells locked
to rows beside a tall item, and in `dense` packing with a few kinds of item, free
or locked to columns.

The code before and after placed the same 54 million items of 2,000,000 random
grids in the same cells, and gave the same boxes, bit for bit, for 2,000,000
random layouts. The tests catch 30 of 37 changes made to the search on purpose.
The other 7 change only the order of areas that start at the same place, or the
cost.

## Sources

- `yoga/algorithm/grid/AutoPlacement.cpp`.
