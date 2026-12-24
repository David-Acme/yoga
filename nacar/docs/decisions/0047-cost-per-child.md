# 0047. The cost of a child does not grow with its siblings

Status: Accepted, 2026-12-23 (auditor).

## Context

The benchmark compares a change with its base, so a cost that grows with the
size of a container does not show when both have it. A survey of 104 shapes and
operations at 250 to 16,000 items
([study](../spikes/2026-12-23-growth-with-size.md)) found several.
[Decision 0046](0046-grid-placement-search.md) took the search of grid
placement; this record takes four more, in the lists of children and of named
areas:

- `YGNodeSwapChild` searched the whole list for the replaced child, so that a
  child listed twice keeps its owner. It is ours: upstream does not search. A
  host that swaps each child to copy a list paid the list for each child.
- `getLayoutChildCount` walked `display: contents` subtrees with `iter++`, which
  copies the iterator and the heap list it walks with.
- `YGNodeFreeRecursive` removed the children one by one from the front, and
  `YGNodeRemoveChild` searched from the front for the last child.
- A grid item placed by name searched the list of areas from its start, in each
  step of the placement that reads it.

## Decision

1. **A node remembers whether it may list a child twice.** It is set when a child
   that has an owner, or that a copy of a tree shares, joins the list, and when a
   list is copied from elsewhere. Only then does a swap search. It takes a spare
   bit: `sizeof(yoga::Node)` stays 680.
2. **The walk increments its iterator in place.** The count of a node with
   `display: contents` children is a function of its own in `Node.cpp`, so that
   the other count stays inlined: with the walk beside it, a layout made one more
   instruction at each call.
3. **A tree is freed without shifting its lists.** The first child leaves as any
   removed child does, which is where the dirtied functions run. The others
   then leave together, all are detached, and they are freed in the same order.
   Removing the last child does not search, unless a child may be listed twice.
4. **Named areas go into a hash table** held in the call, of 512 areas in 2 KB,
   when a grid has at least 16 areas and 16 children. It is filled at the first
   item that asks, and a name listed twice keeps its first area. A longer list is
   searched from its start, as before.

## Consequences

- One swap, one free and one removal of the last child cost about the same at 100 and
  at 16,000 children. A chain of `display: contents` boxes of 16,000 takes
  76,691 instructions per item, not 3,652,205; it still grows, as the study
  says.
- A grid item placed by name costs the same from 16 to 512 areas. Above 512 it
  grows with the list, as before, within 0.05% of the instructions it took. A
  grid with 4 to 15 areas takes 0.5% to 0.8% fewer instructions. No layout
  allocates for the table.
- A list that once took a child with another owner, or a shared one, keeps
  searching on a swap until it is emptied or set from an empty list.
- During the frees of `YGNodeFreeRecursive` the list of the root no longer holds
  the children not yet freed. Only an event subscriber that kept the root could
  see it.
- A use after free is gone: `YGNodeFreeRecursive` read a child that the list held
  twice after freeing it.
- The linked library is 845 bytes smaller with GCC 16 (490,092 bytes of code)
  and 1,211 bytes larger with Clang 23 (371,128), below the
  [ceilings](../reference/benchmark.md#inlining).

Before is `9da89e73`, after is this change with `832dbc76` merged; GCC 16,
release. The sizes are of items, and the grid placed by name has as many areas as
items, so at 1,000 and above it is searched as before. A recursive free of a
root with 4 children takes about 30 instructions more for each child; from 12 it
takes fewer.

| instructions per item                 |        |     4 |    12 |     50 |    100 |    365 |   1,000 |    16,000 |
| ------------------------------------- | ------ | ----: | ----: | -----: | -----: | -----: | ------: | --------: |
| a swap of each child                  | before |   661 |   554 |    689 |    931 |  2,249 |   5,423 |    80,422 |
| a swap of each child                  | after  |   655 |   501 |    443 |    434 |    427 |     426 |       425 |
| a recursive free                      | before |   926 |   633 |    626 |    654 |    764 |   1,014 |     6,669 |
| a recursive free                      | after  |   955 |   605 |    555 |    552 |    555 |     566 |       595 |
| removal from the back                 | before |   586 |   450 |    464 |    549 |  1,040 |   2,229 |    30,353 |
| removal from the back                 | after  |   578 |   419 |    360 |    350 |    343 |     342 |       341 |
| layout of a `display: contents` chain | before | 4,554 | 5,002 | 12,538 | 23,804 | 84,141 | 229,011 | 3,652,205 |
| layout of a `display: contents` chain | after  | 4,096 | 3,588 |  4,448 |  4,877 |  6,176 |   9,053 |    76,691 |
| layout of a grid placed by area name  | before | 4,636 | 3,804 |  3,973 |  4,817 |  7,591 |  18,730 |   163,268 |
| layout of a grid placed by area name  | after  | 4,611 | 3,780 |  3,525 |  3,448 |  3,401 |  18,705 |   163,243 |

## Options considered

- **Count, on each child, the places it takes in a list.** A swap would then
  never search. Lost: a child can be listed by several copies of a list, so the
  count of one list is not on the child.
- **Refuse to list a child twice in `YGNodeSwapChild`.** Lost: two swaps that
  exchange two children list one twice between them.
- **Reverse the list and free from the back.** Lost: the dirtied functions and
  the deallocation events would see another order.
- **A list of areas sorted by name, searched by halves.** Built first. Lost: it
  adds 5 KB of code, costs more than the table for each item (1,048 against 395
  instructions at 48 areas in a loop of lookups alone), pays only from about 48
  areas, and a long list took a buffer of its own, against
  [decision 0007](0007-no-allocations-per-layout.md).
- **The lookup of the table compiled into the placement.** Lost: the search of a
  long list then took 7% to 9% more instructions, though its code was the same.
- **A map built for each placement**, as
  [Chromium](https://chromium.googlesource.com/chromium/src/+/refs/heads/main/third_party/blink/renderer/core/style/grid_area.h)
  and
  [Taffy](https://github.com/DioxusLabs/taffy/blob/main/src/compute/grid/types/named.rs)
  keep. Lost: `std::unordered_map` allocates for each name.
- **An index kept in the style, built by the setters.** No search and no work per
  layout. Lost: `mutableGridTemplateAreas` lets a caller write the list past it.

Reopen the limit of 512 areas, or the index in the style, if a grid with more
named areas shows in a profile.

## Confirmation

`tests/YGGrowthTest.cpp` fails when the cost of one child grows with the number
of its siblings, for each of the four. `tests/YGNodeSwapChildTest.cpp`,
`tests/YGNodeFreeTest.cpp` and `tests/YGGridTemplateAreasTest.cpp` hold what must
not change: the owner of a child listed twice, the order of the frees and of the
dirtied functions, the first area of a name, and no allocation for a name.

Once, for this change: 2 million random grids, 1.1 million of them through the
table, got the same layouts as before.

## Sources

- `yoga/YGNode.cpp`, `yoga/node/Node.{h,cpp}`,
  `yoga/algorithm/grid/AutoPlacement.cpp`.
