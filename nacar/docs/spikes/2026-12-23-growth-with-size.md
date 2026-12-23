# How the cost grows with the size of one container

> **Dated study.** Written 2026-12-23 on `9da89e73`, which has
> [decision 0046](../decisions/0046-grid-placement-search.md). Still valid: the
> program, and the figures of each row on that base. Repaired since: findings 3
> (up to 512 areas), 5, 6, 7 and 8, in
> [this decision](../decisions/draft-cost-per-child.md). The other findings,
> 5b included, were open on that date.

Question: which costs grow with the number of items in one container, and what do
other engines do about them? The benchmark compares a change with its base, so
a cost that both have does not show in it.

Method: user instructions of `YGNodeCalculateLayout` (or of the operation), per
item, at 250, 1,000, 4,000 and 16,000 items; Release build, GCC 16; upstream
`b38f9324`. A finding is a cost per item that grows more than 1.3 times from
1,000 to 16,000 items. `rep movsb` counts as one instruction, so for the rows
that are a vector shift (`op-insert-front`, `op-remove-front`,
`op-free-recursive`) read the cycles column.

The programs are [growth.cpp](2026-12-23-growth-with-size/growth.cpp), linked
with the library under test (`-DUPSTREAM` for upstream),
[run.sh](2026-12-23-growth-with-size/run.sh) for one results file and
[table.py](2026-12-23-growth-with-size/table.py) for the table of two:

```sh
run.sh <growth binary> fork.tsv
run.sh <growth binary of upstream> upstream.tsv
table.py fork.tsv upstream.tsv
```

## Findings

"x" is the growth of the cost of one item, 1,000 to 16,000 (`new` step).

| #   | rows                                                                                                                                  | cost per item, fork                                                                                      | upstream                     | where (cachegrind)                                                                       | why                                                                                                                                                                                               |
| --- | ------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------- | ---------------------------- | ---------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 1   | grid with n columns in one row: points, fr, auto, percent, max-content, fr-min, minmax-limits, baseline; auto-fill, auto-fit          | 12.4k to 147k, x6 to x12                                                                                 | same, x9 to x12              | `AutoPlacement::performAutoPlacement`, 92-93%                                            | `findOverlap` walks every area of the current row: it drops areas by row, never by column. With every item given its place (`-placed` rows) all are flat, 0.97 to 1.04, so track sizing is linear |
| 2   | items locked to a row (after placed items, or spanning two rows); items locked to a column with dense flow; dense flow with n columns | x8 to x12                                                                                                | quadratic or cubic           | same function (step 2 scan, step 4 search)                                               | each search walks all the areas placed so far                                                                                                                                                     |
| 3   | named areas                                                                                                                           | 18.7k to 163k, x8.7                                                                                      | x10.2, and 13 times our cost | the `linesOf` lambda 42%, libc string compare 53%                                        | `GridTemplateAreas::find` is a linear search, run for each item in each placement step. Finding 1 is under it                                                                                     |
| 4   | grid lanes with as many tracks as items (5 scenarios)                                                                                 | 123k to 483k (1,000 to 4,000), aborts at 16,000 under 16 GB; peak memory 76 MB at 1,000, 804 MB at 4,000 | same                         | `TrackSizing::computeItemTrackCrossingFlags` 48%, `calculateGridLanesLayoutInternal` 50% | one sizing item per item per possible start track: items x tracks, in time and memory. Placement then reads every start x span for each item                                                      |
| 5   | chain of nested `display: contents`                                                                                                   | 229k to 3.65M, x16                                                                                       | x15.6, at half our cost      | `free`, `malloc`, `new` 98%                                                              | `Node::getLayoutChildCount` uses `iter++`, which copies the iterator's backtrack list: one `new` per level at every step                                                                          |
| 5b  | the same, after `++iter`                                                                                                              | 9.1k to 76.7k, x8.4 (scratch build)                                                                      | not measured                 | `isIndefiniteMainSizeOfColumnItem` 80%                                                   | it walks the owners past every `display: contents` box before it looks at the item itself (`CalculateLayout.cpp`)                                                                                 |
| 6   | `YGNodeFreeRecursive`                                                                                                                 | x6.6 (cycles x8.9)                                                                                       | same                         | `memmove` 96%                                                                            | removes child 0 each time                                                                                                                                                                         |
| 7   | `YGNodeRemoveChild`, from the back                                                                                                    | x13.6                                                                                                    | same                         | `Node::removeChild` 96%                                                                  | `std::find` from the front                                                                                                                                                                        |
| 8   | `YGNodeSwapChild` over all children                                                                                                   | 5.4k to 80k, x14.8                                                                                       | **flat, 36**                 | `YGNodeSwapChild` 98%                                                                    | ours only (f3d89b32): a linear search for whether the replaced child is still in the list                                                                                                         |
| 9   | insert at the front, remove from the front                                                                                            | x11.6, x8.3                                                                                              | same                         | `memmove`                                                                                | the shift of a `std::vector`                                                                                                                                                                      |
| 10  | items that span a quarter of a growing number of columns                                                                              | 10k to 85k, x8.3                                                                                         | x10.8                        | `TrackSizing::distributeExtraSpaceAcrossSpannedTracks` 64%                               | items x spanned tracks, and both grow here                                                                                                                                                        |

Flat: every flex layout scenario (wrap, grow, shrink with limits, order,
baseline, absolute, percentages, gaps, display none, text), `display: contents`
flat and eight deep, grid implicit rows and columns, one cell, diagonal, fixed
spans, dense with ten columns, grid lanes with ten tracks, depth, clones, config
changes, `YGNodeSetChildren` (quadratic upstream), insert at the back, remove all.

`op-clone-one-item` costs us 1.8k per item and upstream 2: upstream's
`YGNodeSwapChild` does not mark the owner dirty, so its clone returns the old
layout without computing. Not a finding.

## What Chromium and Taffy do, and the recommendation

1. and 2. **Placement.** Chromium keeps a heap of the areas that can still meet a
   later position and drops those behind the cursor
   ([cursor](https://github.com/chromium/chromium/blob/aab128c10815/third_party/blink/renderer/core/layout/grid/grid_placement.cc#L547)).
   It starts a new cursor for each item in dense packing
   ([L109](https://github.com/chromium/chromium/blob/aab128c10815/third_party/blink/renderer/core/layout/grid/grid_placement.cc#L109))
   and for each row-locked item
   ([L247](https://github.com/chromium/chromium/blob/aab128c10815/third_party/blink/renderer/core/layout/grid/grid_placement.cc#L247)),
   so by the code it is quadratic there (not measured). Taffy keeps a merged,
   sorted interval list per row and per column
   ([occupancy](https://github.com/DioxusLabs/taffy/blob/6552ae5054ca/src/compute/grid/types/cell_occupancy.rs#L134)).
   **Repair.** An occupancy structure that answers "next free place" without
   walking the placed areas: a design with a brute-force check.
2. **Named areas.** Both use a map
   ([Chromium](https://github.com/chromium/chromium/blob/aab128c10815/third_party/blink/renderer/core/style/grid_area.h#L254),
   [Taffy](https://github.com/DioxusLabs/taffy/blob/6552ae5054ca/src/compute/grid/types/named.rs#L97)).
   **Repair.** An index of the areas sorted by name, built once per placement and
   only when a container has many. The public setters stay index based. (The
   repair took a hash table instead: see the decision.)
3. **Grid lanes.** [css-grid-3 §3.4.2](https://drafts.csswg.org/css-grid-3/#track-sizing-performance)
   gives the answer: group items by span, placement and baseline group, and size
   one virtual item per group. [Taffy](https://github.com/DioxusLabs/taffy/blob/6552ae5054ca/src/compute/grid/lanes.rs#L753)
   and [Chromium](https://github.com/chromium/chromium/blob/aab128c10815/third_party/blink/renderer/core/layout/grid_lanes/grid_lanes_node.cc#L48)
   do it. **Repair.** The same; one variant keeps the items
   with the largest contributions as real nodes. Placement stays items x tracks,
   as in [Chromium](https://github.com/chromium/chromium/blob/aab128c10815/third_party/blink/renderer/core/layout/grid_lanes/grid_lanes_running_positions.cc#L755),
   without the factor of the span.
4. **`iter++`.** One token. It also saves 7% per item with one `display:
contents` wrapper and 12% with eight. **Repair now.**
   5b. Chromium does this walk when it builds the layout tree, not at each layout
   ([LayoutParent](https://github.com/chromium/chromium/blob/aab128c10815/third_party/blink/renderer/core/dom/layout_tree_builder_traversal.cc#L64));
   Taffy has no `display: contents`. **Repair.** Test the item's own height,
   basis and aspect ratio before walking.
5. to 9. **Child lists.** Taffy also uses a vector and searches from the front
   ([remove_child](https://github.com/DioxusLabs/taffy/blob/6552ae5054ca/src/tree/taffy_tree.rs#L814)),
   and replaces in place
   ([replace](https://github.com/DioxusLabs/taffy/blob/6552ae5054ca/src/tree/taffy_tree.rs#L858));
   Chromium links siblings
   ([L4185](https://github.com/chromium/chromium/blob/aab128c10815/third_party/blink/renderer/core/layout/layout_object.h#L4185)).
   **Repair.** Free: take the child list once and keep the order of the frees.
   Remove: test the last child first. Swap: search only when the owner can hold a
   child twice. Insert and remove at the front: leave them, the API is by index.
6. **Growing spans.** Chromium also
   [loops each item's tracks](https://github.com/chromium/chromium/blob/aab128c10815/third_party/blink/renderer/core/layout/grid/grid_track_sizing_algorithm.cc#L815),
   over sets of repeated tracks. **Leave it**: spans that grow with the grid are
   not a shape anyone writes.

## After the repairs

Instructions per item on the base of the study and with the four repairs of
[the decision](../decisions/draft-cost-per-child.md), which also has `832dbc76`
merged. The counts are of items; `grid-named-areas` has as many areas as items,
so it is searched as before from 513 on.

| scenario          | step           |        |      4 |     12 |     50 |    100 |    250 |    365 |   1,000 |   4,000 |    16,000 |
| ----------------- | -------------- | ------ | -----: | -----: | -----: | -----: | -----: | -----: | ------: | ------: | --------: |
| op-swap-each      | swap-each      | before |    661 |    554 |    689 |    931 |  1,675 |  2,249 |   5,423 |  20,422 |    80,422 |
| op-swap-each      | swap-each      | after  |    655 |    501 |    443 |    434 |    428 |    427 |     426 |     425 |       425 |
| op-free-recursive | free-recursive | before |    926 |    633 |    626 |    654 |    718 |    764 |   1,014 |   2,164 |     6,669 |
| op-free-recursive | free-recursive | after  |    955 |    605 |    555 |    552 |    555 |    555 |     566 |     590 |       595 |
| op-remove-back    | remove-back    | before |    586 |    450 |    464 |    549 |    825 |  1,040 |   2,229 |   7,853 |    30,353 |
| op-remove-back    | remove-back    | after  |    578 |    419 |    360 |    350 |    345 |    343 |     342 |     341 |       341 |
| contents-chain    | new            | before |  4,554 |  5,002 | 12,538 | 23,804 | 57,917 | 84,141 | 229,011 | 913,678 | 3,652,205 |
| contents-chain    | new            | after  |  4,096 |  3,588 |  4,448 |  4,877 |  5,634 |  6,176 |   9,053 |  22,628 |    76,691 |
| contents-chain    | relayout       | before |  3,869 |  4,433 | 12,092 | 23,379 | 57,625 | 83,834 | 228,588 | 913,213 | 3,651,762 |
| contents-chain    | relayout       | after  |  3,508 |  3,049 |  4,036 |  4,483 |  5,243 |  5,788 |   8,653 |  22,176 |    76,262 |
| contents-chain    | width          | before |  3,766 |  4,349 | 12,109 | 23,393 | 57,501 | 91,406 | 245,665 | 972,013 | 3,877,210 |
| contents-chain    | width          | after  |  3,409 |  3,026 |  4,041 |  4,493 |  5,244 |  5,788 |   8,660 |  22,164 |    76,240 |
| contents-flat     | new            | before |  4,438 |  3,686 |  3,406 |  3,369 |  3,351 |  3,348 |   3,334 |   3,330 |     3,332 |
| contents-flat     | new            | after  |  4,190 |  3,443 |  3,165 |  3,128 |  3,110 |  3,106 |   3,093 |   3,089 |     3,091 |
| contents-flat     | relayout       | before |  3,848 |  3,220 |  2,986 |  2,957 |  2,945 |  2,943 |   2,931 |   2,927 |     2,929 |
| contents-flat     | relayout       | after  |  3,632 |  2,999 |  2,761 |  2,732 |  2,719 |  2,717 |   2,705 |   2,701 |     2,703 |
| contents-flat     | width          | before |  3,747 |  3,200 |  3,008 |  2,968 |  2,956 |  2,948 |   2,938 |   2,934 |     2,936 |
| contents-flat     | width          | after  |  3,535 |  2,979 |  2,783 |  2,743 |  2,730 |  2,723 |   2,712 |   2,708 |     2,710 |
| contents-8        | new            | before | 15,100 | 14,039 | 13,640 | 13,587 | 13,555 | 13,551 |  13,539 |  13,534 |    13,533 |
| contents-8        | new            | after  | 13,264 | 12,360 | 12,023 | 11,978 | 11,952 | 11,949 |  11,939 |  11,935 |    11,934 |
| contents-8        | relayout       | before | 14,012 | 13,371 | 13,128 | 13,101 | 13,086 | 13,085 |  13,077 |  13,075 |    13,074 |
| contents-8        | relayout       | after  | 12,436 | 11,788 | 11,546 | 11,518 | 11,502 | 11,501 |  11,493 |  11,490 |    11,490 |
| contents-8        | width          | before | 13,898 | 13,346 | 13,149 | 13,112 | 13,097 | 13,091 |  13,084 |  13,082 |    13,081 |
| contents-8        | width          | after  | 12,325 | 11,764 | 11,567 | 11,528 | 11,513 | 11,507 |  11,500 |  11,498 |    11,497 |
| grid-contents     | new            | before |  8,570 |  6,514 |  5,720 |  5,599 |  5,524 |  5,505 |   5,479 |   5,467 |     5,467 |
| grid-contents     | new            | after  |  8,366 |  6,283 |  5,478 |  5,354 |  5,279 |  5,260 |   5,234 |   5,222 |     5,222 |
| grid-contents     | relayout       | before |  6,848 |  5,417 |  4,864 |  4,775 |  4,728 |  4,712 |   4,689 |   4,680 |     4,680 |
| grid-contents     | relayout       | after  |  6,646 |  5,207 |  4,650 |  4,560 |  4,514 |  4,497 |   4,474 |   4,465 |     4,465 |
| grid-contents     | width          | before |  6,651 |  5,352 |  4,849 |  4,765 |  4,724 |  4,710 |   4,689 |   4,679 |     4,680 |
| grid-contents     | width          | after  |  6,457 |  5,144 |  4,635 |  4,551 |  4,509 |  4,495 |   4,474 |   4,464 |     4,465 |
| grid-named-areas  | new            | before |  4,636 |  3,804 |  3,973 |  4,817 |  5,841 |  7,591 |  18,730 |  52,709 |   163,268 |
| grid-named-areas  | new            | after  |  4,611 |  3,780 |  3,525 |  3,448 |  3,408 |  3,401 |  18,705 |  52,684 |   163,243 |
| grid-named-areas  | relayout       | before |  3,828 |  3,030 |  3,204 |  4,053 |  5,073 |  6,818 |  17,957 |  51,935 |   162,494 |
| grid-named-areas  | relayout       | after  |  3,826 |  3,033 |  2,753 |  2,697 |  2,663 |  2,654 |  17,962 |  51,940 |   162,499 |
| grid-named-areas  | width          | before |  3,634 |  2,965 |  3,186 |  4,045 |  5,070 |  6,816 |  17,956 |  51,935 |   162,494 |
| grid-named-areas  | width          | after  |  3,639 |  2,970 |  2,736 |  2,689 |  2,660 |  2,652 |  17,961 |  51,940 |   162,499 |

## All rows

| scenario                        | step            |     250 |   1,000 |     4,000 |    16,000 |    growth | upstream at 1,000 | upstream growth | cycles growth |
| ------------------------------- | --------------- | ------: | ------: | --------: | --------: | --------: | ----------------: | --------------: | ------------: |
| contents-8                      | new             |  13,555 |  13,539 |    13,534 |    13,533 |      1.00 |            14,454 |            1.00 |          1.35 |
| contents-8                      | relayout        |  13,086 |  13,077 |    13,075 |    13,074 |      1.00 |            14,030 |            1.00 |          1.73 |
| contents-8                      | width           |  13,096 |  13,084 |    13,082 |    13,081 |      1.00 |            14,040 |            1.00 |          1.67 |
| contents-chain                  | new             |  57,917 | 229,012 |   913,678 | 3,652,205 | **15.95** |           118,743 |           15.57 |         16.37 |
| contents-chain                  | relayout        |  57,625 | 228,588 |   913,213 | 3,651,762 | **15.98** |           144,059 |           16.80 |         15.88 |
| contents-chain                  | width           |  57,501 | 245,665 |   972,014 | 3,877,210 | **15.78** |           118,383 |           20.43 |         16.99 |
| contents-flat                   | new             |   3,351 |   3,334 |     3,330 |     3,332 |      1.00 |             3,888 |            1.00 |          1.39 |
| contents-flat                   | relayout        |   2,945 |   2,931 |     2,927 |     2,929 |      1.00 |             3,519 |            1.00 |          1.69 |
| contents-flat                   | width           |   2,956 |   2,938 |     2,934 |     2,936 |      1.00 |             3,529 |            1.00 |          1.84 |
| depth-absolute                  | new             |   1,808 |   1,799 |     1,797 |     1,796 |      1.00 |                 - |               - |          1.34 |
| depth-absolute                  | relayout        |   1,415 |   1,404 |     1,402 |     1,401 |      1.00 |                 - |               - |          1.10 |
| depth-absolute                  | width           |   1,413 |   1,404 |     1,402 |     1,401 |      1.00 |                 - |               - |          1.34 |
| depth-grid                      | new             |   4,649 |   4,611 |     4,600 |     4,598 |      1.00 |                 - |               - |          1.02 |
| depth-grid                      | relayout        |   3,487 |   3,456 |     3,448 |     3,446 |      1.00 |                 - |               - |          1.27 |
| depth-grid                      | width           |   4,320 |   4,292 |     4,284 |     4,283 |      1.00 |                 - |               - |          1.18 |
| depth-row                       | new             |   2,159 |   2,152 |     2,150 |     2,149 |      1.00 |                 - |               - |          1.46 |
| depth-row                       | relayout        |   1,765 |   1,757 |     1,755 |     1,754 |      1.00 |                 - |               - |          1.65 |
| depth-row                       | width           |   1,776 |   1,764 |     1,762 |     1,761 |      1.00 |                 - |               - |          1.48 |
| flex-absolute                   | new             |   1,734 |   1,726 |     1,724 |     1,723 |      1.00 |             2,029 |            1.00 |          1.15 |
| flex-absolute                   | relayout        |   1,341 |   1,331 |     1,329 |     1,328 |      1.00 |             1,672 |            1.00 |          1.33 |
| flex-absolute                   | width           |   1,339 |   1,331 |     1,329 |     1,328 |      1.00 |             1,672 |            1.00 |          1.31 |
| flex-align-content-between      | new             |   1,753 |   1,748 |     1,747 |     1,747 |      1.00 |             2,328 |            1.00 |          1.33 |
| flex-align-content-between      | relayout        |   1,358 |   1,353 |     1,352 |     1,352 |      1.00 |             1,971 |            1.00 |          1.47 |
| flex-align-content-between      | width           |   1,369 |   1,361 |     1,359 |     1,359 |      1.00 |             1,982 |            1.00 |          1.44 |
| flex-aspect-ratio               | new             |   2,625 |   2,618 |     2,617 |     2,616 |      1.00 |             3,167 |            1.00 |          1.03 |
| flex-aspect-ratio               | relayout        |   1,876 |   1,854 |     1,848 |     1,847 |      1.00 |             2,467 |            1.00 |          1.10 |
| flex-aspect-ratio               | width           |   1,898 |   1,864 |     1,856 |     1,854 |      0.99 |             2,479 |            1.00 |          1.24 |
| flex-auto-margin                | new             |   2,309 |   2,303 |     2,301 |     2,301 |      1.00 |             2,895 |            1.00 |          1.26 |
| flex-auto-margin                | relayout        |   1,875 |   1,867 |     1,865 |     1,865 |      1.00 |             2,516 |            1.00 |          1.52 |
| flex-auto-margin                | width           |   1,889 |   1,875 |     1,873 |     1,872 |      1.00 |             2,527 |            1.00 |          1.62 |
| flex-auto-margin-one-line       | new             |   2,132 |   2,124 |     2,123 |     2,122 |      1.00 |             2,880 |            1.00 |          0.94 |
| flex-auto-margin-one-line       | relayout        |   1,690 |   1,683 |     1,682 |     1,681 |      1.00 |             2,498 |            1.00 |          2.20 |
| flex-auto-margin-one-line       | width           |   1,688 |   1,683 |     1,681 |     1,681 |      1.00 |             2,497 |            1.00 |          3.11 |
| flex-auto-width-row             | new             |   1,530 |   1,522 |     1,520 |     1,519 |      1.00 |             2,061 |            1.00 |          1.16 |
| flex-auto-width-row             | relayout        |   1,136 |   1,127 |     1,125 |     1,124 |      1.00 |             1,705 |            1.00 |          1.40 |
| flex-auto-width-row             | width           |   1,314 |   1,303 |     1,301 |     1,300 |      1.00 |             2,025 |            1.00 |          1.60 |
| flex-auto-width-wrap            | new             |   1,724 |   1,717 |     1,715 |     1,714 |      1.00 |             2,274 |            1.00 |          1.13 |
| flex-auto-width-wrap            | relayout        |   1,331 |   1,322 |     1,320 |     1,319 |      1.00 |             1,918 |            1.00 |          1.51 |
| flex-auto-width-wrap            | width           |   1,529 |   1,518 |     1,516 |     1,515 |      1.00 |             2,266 |            1.00 |          1.48 |
| flex-baseline                   | new             |   1,891 |   1,884 |     1,883 |     1,882 |      1.00 |             2,442 |            1.00 |          1.14 |
| flex-baseline                   | relayout        |   1,497 |   1,490 |     1,488 |     1,487 |      1.00 |             2,086 |            1.00 |          1.51 |
| flex-baseline                   | width           |   1,508 |   1,497 |     1,495 |     1,494 |      1.00 |             2,095 |            1.00 |          1.57 |
| flex-baseline-one-line          | new             |   2,005 |   1,998 |     1,996 |     1,995 |      1.00 |             2,681 |            1.00 |          1.50 |
| flex-baseline-one-line          | relayout        |   1,609 |   1,602 |     1,601 |     1,600 |      1.00 |             2,325 |            1.00 |          1.96 |
| flex-baseline-one-line          | width           |   1,608 |   1,602 |     1,601 |     1,600 |      1.00 |             2,324 |            1.00 |          2.51 |
| flex-column                     | new             |   1,546 |   1,539 |     1,537 |     1,536 |      1.00 |             1,987 |            1.00 |          1.23 |
| flex-column                     | relayout        |   1,153 |   1,144 |     1,142 |     1,141 |      1.00 |             1,631 |            1.00 |          1.39 |
| flex-column                     | width           |   1,151 |   1,144 |     1,142 |     1,141 |      1.00 |             1,631 |            1.00 |          1.60 |
| flex-column-wrap-many           | new             |   1,719 |   1,713 |     1,712 |     1,711 |      1.00 |             2,267 |            1.00 |          1.05 |
| flex-column-wrap-many           | relayout        |   1,335 |   1,321 |     1,317 |     1,316 |      1.00 |             1,915 |            1.00 |          1.46 |
| flex-column-wrap-many           | width           |   1,334 |   1,320 |     1,317 |     1,316 |      1.00 |             1,914 |            1.00 |          1.37 |
| flex-column-wrap-one            | new             |   2,512 |   2,506 |     2,505 |     2,504 |      1.00 |             3,429 |            1.01 |          1.03 |
| flex-column-wrap-one            | relayout        |   2,119 |   2,111 |     2,110 |     2,109 |      1.00 |             3,072 |            1.01 |          1.21 |
| flex-column-wrap-one            | width           |   2,117 |   2,111 |     2,110 |     2,109 |      1.00 |             3,072 |            1.01 |          1.31 |
| flex-display-none-half          | new             |   1,119 |   1,104 |     1,102 |     1,104 |      1.00 |             1,598 |            1.00 |          2.26 |
| flex-display-none-half          | relayout        |     914 |     902 |       900 |       902 |      1.00 |             1,415 |            1.00 |          3.12 |
| flex-display-none-half          | width           |     919 |     906 |       903 |       906 |      1.00 |             1,421 |            1.00 |          2.70 |
| flex-gap                        | new             |   1,940 |   1,933 |     1,931 |     1,931 |      1.00 |             2,618 |            1.00 |          1.00 |
| flex-gap                        | relayout        |   1,546 |   1,539 |     1,536 |     1,536 |      1.00 |             2,261 |            1.00 |          1.29 |
| flex-gap                        | width           |   1,557 |   1,549 |     1,547 |     1,547 |      1.00 |             2,274 |            1.00 |          1.61 |
| flex-grow                       | new             |   2,063 |   2,054 |     2,073 |     2,077 |      1.01 |             2,832 |            1.02 |          1.05 |
| flex-grow                       | relayout        |   1,670 |   1,659 |     1,678 |     1,682 |      1.01 |             2,476 |            1.02 |          1.65 |
| flex-grow                       | width           |   2,087 |   2,093 |     2,077 |     2,090 |      1.00 |             2,888 |            1.00 |          1.45 |
| flex-grow-max                   | new             |   3,636 |   3,626 |     3,624 |     3,623 |      1.00 |             4,463 |            1.00 |          1.10 |
| flex-grow-max                   | relayout        |   3,172 |   3,161 |     3,158 |     3,157 |      1.00 |             4,034 |            1.00 |          1.33 |
| flex-grow-max                   | width           |   3,333 |   3,325 |     3,323 |     3,323 |      1.00 |             4,186 |            1.00 |          1.11 |
| flex-order-reverse              | new             |   1,849 |   1,853 |     1,869 |     1,888 |      1.02 |             2,354 |            1.01 |          1.12 |
| flex-order-reverse              | relayout        |   1,449 |   1,457 |     1,474 |     1,493 |      1.02 |             1,994 |            1.01 |          1.11 |
| flex-order-reverse              | width           |   1,460 |   1,465 |     1,481 |     1,500 |      1.02 |             2,003 |            1.01 |          1.25 |
| flex-order-shuffled             | new             |   1,912 |   1,928 |     1,947 |     1,996 |      1.04 |             2,402 |            1.02 |          1.87 |
| flex-order-shuffled             | relayout        |   1,513 |   1,532 |     1,552 |     1,601 |      1.05 |             2,041 |            1.02 |          2.44 |
| flex-order-shuffled             | width           |   1,523 |   1,539 |     1,559 |     1,608 |      1.04 |             2,051 |            1.02 |          2.37 |
| flex-percent                    | new             |   3,317 |   3,311 |     3,309 |     3,308 |      1.00 |             4,217 |            1.00 |          1.15 |
| flex-percent                    | relayout        |   3,114 |   3,107 |     3,105 |     3,104 |      1.00 |             3,522 |            1.00 |          1.20 |
| flex-percent                    | width           |   3,367 |   3,362 |     3,359 |     3,359 |      1.00 |             4,326 |            1.00 |          1.15 |
| flex-relative                   | new             |   2,042 |   2,035 |     2,034 |     2,033 |      1.00 |             2,573 |            1.00 |          1.26 |
| flex-relative                   | relayout        |   1,648 |   1,641 |     1,639 |     1,638 |      1.00 |             2,217 |            1.00 |          1.34 |
| flex-relative                   | width           |   1,659 |   1,648 |     1,646 |     1,645 |      1.00 |             2,226 |            1.00 |          1.40 |
| flex-row                        | new             |   1,737 |   1,729 |     1,728 |     1,727 |      1.00 |             2,393 |            1.00 |          1.23 |
| flex-row                        | relayout        |   1,341 |   1,334 |     1,333 |     1,332 |      1.00 |             2,037 |            1.00 |          1.68 |
| flex-row                        | width           |   1,339 |   1,334 |     1,332 |     1,332 |      1.00 |             2,036 |            1.00 |          2.00 |
| flex-row-reverse                | new             |   1,822 |   1,815 |     1,814 |     1,813 |      1.00 |             2,351 |            1.00 |          1.13 |
| flex-row-reverse                | relayout        |   1,429 |   1,421 |     1,419 |     1,418 |      1.00 |             1,995 |            1.00 |          1.64 |
| flex-row-reverse                | width           |   1,439 |   1,428 |     1,426 |     1,425 |      1.00 |             2,005 |            1.00 |          1.66 |
| flex-row-wrap-many              | new             |   1,755 |   1,748 |     1,747 |     1,746 |      1.00 |             2,286 |            1.00 |          1.11 |
| flex-row-wrap-many              | relayout        |   1,361 |   1,354 |     1,352 |     1,351 |      1.00 |             1,930 |            1.00 |          1.37 |
| flex-row-wrap-many              | width           |   1,372 |   1,361 |     1,359 |     1,358 |      1.00 |             1,939 |            1.00 |          1.42 |
| flex-row-wrap-one               | new             |   2,561 |   2,554 |     2,553 |     2,552 |      1.00 |             3,459 |            1.01 |          0.97 |
| flex-row-wrap-one               | relayout        |   2,167 |   2,160 |     2,158 |     2,157 |      1.00 |             3,102 |            1.01 |          1.25 |
| flex-row-wrap-one               | width           |   2,166 |   2,159 |     2,158 |     2,157 |      1.00 |             3,102 |            1.01 |          1.25 |
| flex-shrink                     | new             |   2,115 |   2,106 |     2,125 |     2,129 |      1.01 |             2,928 |            1.02 |          1.33 |
| flex-shrink                     | relayout        |   1,721 |   1,711 |     1,730 |     1,734 |      1.01 |             2,571 |            1.02 |          1.41 |
| flex-shrink                     | width           |   2,139 |   2,131 |     2,129 |     2,128 |      1.00 |             2,985 |            1.00 |          1.18 |
| flex-shrink-min                 | new             |   3,282 |   3,270 |     3,281 |     3,280 |      1.00 |             4,230 |            1.00 |          1.17 |
| flex-shrink-min                 | relayout        |   2,827 |   2,816 |     2,827 |     2,826 |      1.00 |             3,811 |            1.00 |          1.33 |
| flex-shrink-min                 | width           |   2,943 |   2,931 |     2,942 |     2,928 |      1.00 |             3,918 |            1.00 |          1.42 |
| flex-stretch                    | new             |   2,523 |   2,516 |     2,515 |     2,514 |      1.00 |             3,102 |            1.00 |          1.12 |
| flex-stretch                    | relayout        |   1,668 |   1,631 |     1,622 |     1,620 |      0.99 |             2,270 |            1.00 |          1.34 |
| flex-stretch                    | width           |   1,681 |   1,640 |     1,629 |     1,627 |      0.99 |             2,281 |            1.00 |          1.23 |
| flex-text                       | new             |   3,191 |   3,184 |     3,182 |     3,182 |      1.00 |             4,227 |            1.00 |          1.19 |
| flex-text                       | relayout        |   2,176 |   2,166 |     2,163 |     2,163 |      1.00 |             3,390 |            1.00 |          1.30 |
| flex-text                       | width           |   2,040 |   2,027 |     2,024 |     2,023 |      1.00 |             3,237 |            1.00 |          1.38 |
| flex-wrap-reverse               | new             |   1,835 |   1,828 |     1,827 |     1,826 |      1.00 |             2,371 |            1.00 |          1.18 |
| flex-wrap-reverse               | relayout        |   1,442 |   1,434 |     1,432 |     1,431 |      1.00 |             2,015 |            1.00 |          1.26 |
| flex-wrap-reverse               | width           |   1,452 |   1,441 |     1,439 |     1,438 |      1.00 |             2,025 |            1.00 |          1.32 |
| grid-absolute                   | new             |   1,826 |   1,802 |     1,796 |     1,795 |      1.00 |             2,202 |            1.00 |          0.98 |
| grid-absolute                   | relayout        |   1,057 |   1,034 |     1,028 |     1,026 |      0.99 |             1,487 |            1.00 |          1.20 |
| grid-absolute                   | width           |   1,053 |   1,033 |     1,028 |     1,026 |      0.99 |             1,486 |            1.00 |          1.21 |
| grid-autofill                   | new             |   5,790 |  12,516 |    39,510 |    79,953 |  **6.39** |            18,070 |            9.30 |          6.30 |
| grid-autofill                   | relayout        |   5,012 |  11,741 |    38,735 |    79,178 |  **6.74** |            17,356 |            9.64 |          6.66 |
| grid-autofill                   | width           |   4,609 |  10,122 |    32,258 |    79,178 |  **7.82** |            16,264 |           10.29 |          7.78 |
| grid-autofill-placed            | new             |   3,255 |   3,238 |     3,233 |     3,161 |      0.98 |             4,376 |            0.98 |          0.95 |
| grid-autofill-placed            | relayout        |   2,486 |   2,465 |     2,459 |     2,387 |      0.97 |             3,664 |            0.98 |          0.84 |
| grid-autofill-placed            | width           |   2,961 |   2,936 |     2,930 |     2,387 |      0.81 |             4,183 |            0.86 |          0.87 |
| grid-autofit                    | new             |   5,903 |  12,624 |    39,616 |    80,045 |  **6.34** |            18,176 |            9.25 |          6.19 |
| grid-autofit                    | relayout        |   5,119 |  11,847 |    38,841 |    79,271 |  **6.69** |            17,462 |            9.59 |          6.77 |
| grid-autofit                    | width           |   4,712 |  10,227 |    32,360 |    79,271 |  **7.75** |            16,366 |           10.23 |          8.00 |
| grid-autofit-empty              | new             |     289 |     151 |       116 |        68 |      0.45 |               170 |            0.41 |          0.28 |
| grid-autofit-empty              | relayout        |     245 |     140 |       113 |        67 |      0.48 |               159 |            0.44 |          0.45 |
| grid-autofit-empty              | width           |     233 |     129 |       103 |        67 |      0.52 |               148 |            0.47 |          0.52 |
| grid-autofit-placed             | new             |   3,368 |   3,345 |     3,339 |     3,254 |      0.97 |             4,481 |            0.98 |          0.97 |
| grid-autofit-placed             | relayout        |   2,593 |   2,571 |     2,565 |     2,480 |      0.96 |             3,770 |            0.98 |          1.13 |
| grid-autofit-placed             | width           |   3,063 |   3,041 |     3,034 |     2,480 |      0.82 |             4,286 |            0.86 |          0.82 |
| grid-baseline                   | new             |   5,164 |   5,127 |     5,117 |     5,114 |      1.00 |            13,743 |            8.64 |          1.03 |
| grid-baseline                   | relayout        |   4,013 |   3,982 |     3,973 |     3,971 |      1.00 |            12,671 |            9.29 |          1.11 |
| grid-baseline                   | width           |   4,845 |   4,818 |     4,810 |     4,808 |      1.00 |            13,434 |            8.82 |          1.09 |
| grid-baseline-one-row           | new             |   6,293 |  13,018 |    40,011 |   148,009 | **11.37** |            18,592 |           11.49 |         10.08 |
| grid-baseline-one-row           | relayout        |   5,519 |  12,248 |    39,241 |   147,240 | **12.02** |            17,890 |           11.90 |         11.96 |
| grid-baseline-one-row           | width           |   5,516 |  12,247 |    39,241 |   147,240 | **12.02** |            17,889 |           11.90 |         11.37 |
| grid-baseline-one-row-placed    | new             |   3,757 |   3,739 |     3,734 |     3,733 |      1.00 |             4,897 |            1.00 |          1.04 |
| grid-baseline-one-row-placed    | relayout        |   2,993 |   2,972 |     2,965 |     2,964 |      1.00 |             4,198 |            1.00 |          1.23 |
| grid-baseline-one-row-placed    | width           |   2,990 |   2,971 |     2,965 |     2,964 |      1.00 |             4,197 |            1.00 |          1.26 |
| grid-column-locked              | new             |   4,441 |   4,410 |     4,403 |     4,401 |      1.00 |             9,418 |            7.37 |          1.12 |
| grid-column-locked              | relayout        |   3,290 |   3,259 |     3,251 |     3,249 |      1.00 |             8,337 |            8.20 |          1.34 |
| grid-column-locked              | width           |   4,122 |   4,095 |     4,088 |     4,086 |      1.00 |             9,100 |            7.59 |          1.13 |
| grid-column-locked-dense        | new             |   6,404 |  11,257 |    30,751 |   108,749 |  **9.66** |           142,461 |               - |          9.95 |
| grid-column-locked-dense        | relayout        |   5,253 |  10,105 |    29,599 |   107,597 | **10.65** |           141,381 |               - |         10.04 |
| grid-column-locked-dense        | width           |   6,086 |  10,941 |    30,436 |   108,434 |  **9.91** |           142,144 |               - |          9.75 |
| grid-columns-auto               | new             |   7,033 |  13,755 |    40,769 |   148,771 | **10.82** |            19,403 |           11.05 |         10.85 |
| grid-columns-auto               | relayout        |   5,875 |  12,600 |    39,615 |   147,618 | **11.72** |            18,317 |           11.65 |         11.17 |
| grid-columns-auto               | width           |   6,733 |  13,463 |    40,457 |   148,456 | **11.03** |            19,138 |           11.19 |         10.72 |
| grid-columns-auto-placed        | new             |   4,498 |   4,477 |     4,492 |     4,491 |      1.00 |             5,709 |            1.01 |          0.99 |
| grid-columns-auto-placed        | relayout        |   3,349 |   3,324 |     3,340 |     3,338 |      1.00 |             4,625 |            1.01 |          1.19 |
| grid-columns-auto-placed        | width           |   4,207 |   4,187 |     4,182 |     4,183 |      1.00 |             5,446 |            1.00 |          1.02 |
| grid-columns-fr                 | new             |   6,924 |  13,642 |    40,655 |   148,657 | **10.90** |            19,275 |           11.12 |         10.75 |
| grid-columns-fr                 | relayout        |   5,767 |  12,490 |    39,505 |   147,507 | **11.81** |            18,195 |           11.72 |         11.76 |
| grid-columns-fr                 | width           |   6,626 |  13,353 |    40,347 |   148,346 | **11.11** |            19,015 |           11.25 |         10.96 |
| grid-columns-fr-placed          | new             |   4,389 |   4,364 |     4,379 |     4,376 |      1.00 |             5,581 |            1.01 |          1.06 |
| grid-columns-fr-placed          | relayout        |   3,241 |   3,214 |     3,229 |     3,226 |      1.00 |             4,503 |            1.01 |          1.14 |
| grid-columns-fr-placed          | width           |   4,100 |   4,077 |     4,071 |     4,071 |      1.00 |             5,323 |            1.00 |          1.15 |
| grid-columns-max-content        | new             |   7,257 |  13,979 |    40,971 |   148,970 | **10.66** |            20,744 |           10.40 |         10.38 |
| grid-columns-max-content        | relayout        |   6,765 |  13,493 |    40,487 |   148,485 | **11.00** |            20,455 |           10.53 |         11.22 |
| grid-columns-max-content        | width           |   6,763 |  13,492 |    40,487 |   148,485 | **11.01** |            20,454 |           10.53 |         10.86 |
| grid-columns-max-content-placed | new             |   4,722 |   4,701 |     4,695 |     4,694 |      1.00 |             7,050 |            1.00 |          1.02 |
| grid-columns-max-content-placed | relayout        |   4,239 |   4,217 |     4,211 |     4,210 |      1.00 |             6,763 |            1.00 |          1.19 |
| grid-columns-max-content-placed | width           |   4,237 |   4,216 |     4,211 |     4,210 |      1.00 |             6,762 |            1.00 |          1.13 |
| grid-columns-percent            | new             |   5,704 |  12,431 |    39,446 |   147,448 | **11.86** |            17,983 |           11.85 |         11.88 |
| grid-columns-percent            | relayout        |   4,926 |  11,655 |    38,671 |   146,674 | **12.58** |            17,268 |           12.30 |         13.05 |
| grid-columns-percent            | width           |   5,786 |  12,518 |    39,513 |   147,512 | **11.78** |            18,089 |           11.78 |         12.16 |
| grid-columns-points             | new             |   5,706 |  12,433 |    39,426 |   147,424 | **11.86** |            17,987 |           11.84 |         12.83 |
| grid-columns-points             | relayout        |   4,928 |  11,657 |    38,652 |   146,650 | **12.58** |            17,272 |           12.29 |         12.31 |
| grid-columns-points             | width           |   4,925 |  11,657 |    38,651 |   146,650 | **12.58** |            17,272 |           12.29 |         12.54 |
| grid-columns-points-placed      | new             |   3,171 |   3,154 |     3,149 |     3,148 |      1.00 |             4,292 |            1.00 |          1.10 |
| grid-columns-points-placed      | relayout        |   2,402 |   2,381 |     2,376 |     2,374 |      1.00 |             3,581 |            1.00 |          1.31 |
| grid-columns-points-placed      | width           |   2,399 |   2,381 |     2,375 |     2,374 |      1.00 |             3,580 |            1.00 |          1.23 |
| grid-contents                   | new             |   5,524 |   5,479 |     5,467 |     5,467 |      1.00 |            14,718 |            8.13 |          1.45 |
| grid-contents                   | relayout        |   4,728 |   4,689 |     4,680 |     4,680 |      1.00 |            13,990 |            8.50 |          1.38 |
| grid-contents                   | width           |   4,724 |   4,689 |     4,679 |     4,680 |      1.00 |            13,989 |            8.51 |          1.45 |
| grid-dense                      | new             |   4,321 |   4,291 |     4,283 |     4,281 |      1.00 |         1,186,098 |               - |          1.02 |
| grid-dense                      | relayout        |   3,450 |   3,420 |     3,414 |     3,411 |      1.00 |         1,185,292 |               - |          0.98 |
| grid-dense                      | width           |   4,284 |   4,256 |     4,250 |     4,248 |      1.00 |         1,186,055 |               - |          1.06 |
| grid-dense-columns              | new             |   5,800 |  12,527 |    39,520 |   147,518 | **11.78** |         2,180,652 |               - |         10.98 |
| grid-dense-columns              | relayout        |   5,022 |  11,751 |    38,746 |   146,744 | **12.49** |         2,179,938 |               - |         12.05 |
| grid-dense-columns              | width           |   5,019 |  11,751 |    38,745 |   146,744 | **12.49** |         2,179,937 |               - |         12.41 |
| grid-diagonal                   | new             |   4,640 |   4,618 |     4,634 |     4,520 |      0.98 |             5,842 |            0.99 |          1.22 |
| grid-diagonal                   | relayout        |   3,487 |   3,464 |     3,479 |     3,365 |      0.97 |             4,758 |            0.99 |          1.28 |
| grid-diagonal                   | width           |   4,346 |   4,326 |     4,321 |     4,206 |      0.97 |             5,579 |            0.98 |          1.24 |
| grid-display-none-half          | new             |   2,498 |   2,461 |     2,451 |     2,452 |      1.00 |             5,283 |            5.97 |          1.52 |
| grid-display-none-half          | relayout        |   1,903 |   1,879 |     1,871 |     1,872 |      1.00 |             4,735 |            6.54 |          1.34 |
| grid-display-none-half          | width           |   2,321 |   2,297 |     2,289 |     2,290 |      1.00 |             5,116 |            6.13 |          1.66 |
| grid-fr-min                     | new             |   6,468 |  13,269 |    40,302 |   148,382 | **11.18** |            18,927 |           11.31 |         11.15 |
| grid-fr-min                     | relayout        |   5,684 |  12,493 |    39,527 |   147,608 | **11.82** |            18,213 |           11.71 |         12.22 |
| grid-fr-min                     | width           |   5,644 |  12,335 |    39,311 |   147,301 | **11.94** |            18,044 |           11.81 |         11.98 |
| grid-fr-min-placed              | new             |   3,933 |   3,991 |     4,025 |     4,104 |      1.03 |             5,232 |            1.02 |          1.03 |
| grid-fr-min-placed              | relayout        |   3,159 |   3,217 |     3,252 |     3,330 |      1.04 |             4,521 |            1.02 |          1.22 |
| grid-fr-min-placed              | width           |   3,119 |   3,059 |     3,036 |     3,023 |      0.99 |             4,352 |            0.99 |          1.20 |
| grid-gap                        | new             |   4,663 |   4,626 |     4,615 |     4,613 |      1.00 |            13,246 |            8.93 |          1.00 |
| grid-gap                        | relayout        |   3,503 |   3,471 |     3,463 |     3,461 |      1.00 |            12,162 |            9.63 |          1.08 |
| grid-gap                        | width           |   4,335 |   4,307 |     4,299 |     4,298 |      1.00 |            12,925 |            9.12 |          1.11 |
| grid-implicit-columns           | new             |   3,261 |   3,231 |     3,239 |     3,245 |      1.00 |            11,990 |            9.76 |          1.06 |
| grid-implicit-columns           | relayout        |   2,478 |   2,457 |     2,467 |     2,474 |      1.01 |            11,267 |           10.32 |          1.26 |
| grid-implicit-columns           | width           |   2,868 |   2,849 |     2,865 |     2,868 |      1.01 |            11,622 |           10.04 |          1.14 |
| grid-implicit-rows              | new             |   4,573 |   4,537 |     4,527 |     4,525 |      1.00 |            13,136 |            8.99 |          1.05 |
| grid-implicit-rows              | relayout        |   3,413 |   3,383 |     3,375 |     3,373 |      1.00 |            12,052 |            9.71 |          1.13 |
| grid-implicit-rows              | width           |   4,246 |   4,219 |     4,211 |     4,210 |      1.00 |            12,815 |            9.19 |          1.09 |
| grid-minmax-limits              | new             |   5,856 |  12,592 |    39,598 |   147,609 | **11.72** |            18,178 |           11.73 |         11.36 |
| grid-minmax-limits              | relayout        |   5,074 |  11,816 |    38,824 |   146,835 | **12.43** |            17,463 |           12.17 |         12.36 |
| grid-minmax-limits              | width           |   5,332 |  12,069 |    39,064 |   147,063 | **12.19** |            17,693 |           12.02 |         12.46 |
| grid-minmax-limits-placed       | new             |   3,321 |   3,314 |     3,322 |     3,331 |      1.01 |             4,484 |            1.00 |          1.08 |
| grid-minmax-limits-placed       | relayout        |   2,549 |   2,540 |     2,548 |     2,557 |      1.01 |             3,771 |            1.00 |          1.51 |
| grid-minmax-limits-placed       | width           |   2,806 |   2,793 |     2,788 |     2,521 |      0.90 |             4,001 |            0.94 |          1.38 |
| grid-named-areas                | new             |   5,841 |  18,726 |    52,708 |   163,268 |  **8.72** |           253,894 |           10.17 |          7.56 |
| grid-named-areas                | relayout        |   5,073 |  17,954 |    51,934 |   162,494 |  **9.05** |           253,182 |           10.19 |          8.55 |
| grid-named-areas                | width           |   5,070 |  17,953 |    51,934 |   162,494 |  **9.05** |           253,182 |           10.19 |          8.78 |
| grid-one-cell                   | new             |   4,330 |   4,309 |     4,304 |     4,302 |      1.00 |             5,549 |            1.00 |          0.92 |
| grid-one-cell                   | relayout        |   3,179 |   3,156 |     3,151 |     3,149 |      1.00 |             4,466 |            1.00 |          1.16 |
| grid-one-cell                   | width           |   4,011 |   3,992 |     3,987 |     3,986 |      1.00 |             5,229 |            1.00 |          1.19 |
| grid-order-shuffled             | new             |   4,732 |   4,717 |     4,727 |     4,775 |      1.01 |            13,136 |            8.99 |          1.46 |
| grid-order-shuffled             | relayout        |   3,563 |   3,561 |     3,574 |     3,622 |      1.02 |            12,052 |            9.71 |          1.70 |
| grid-order-shuffled             | width           |   4,396 |   4,397 |     4,411 |     4,459 |      1.01 |            12,815 |            9.19 |          1.94 |
| grid-row-locked                 | new             |   4,700 |   4,678 |     4,694 |     4,696 |      1.00 |            12,277 |            8.95 |          1.02 |
| grid-row-locked                 | relayout        |   3,551 |   3,525 |     3,541 |     3,543 |      1.01 |            11,193 |            9.71 |          1.41 |
| grid-row-locked                 | width           |   4,409 |   4,387 |     4,383 |     4,382 |      1.00 |            12,014 |            9.12 |          1.17 |
| grid-row-locked-after-placed    | new             |   5,742 |   8,909 |    21,674 |    72,677 |  **8.16** |            12,249 |            8.96 |          6.56 |
| grid-row-locked-after-placed    | relayout        |   4,592 |   7,755 |    20,522 |    71,524 |  **9.22** |            11,166 |            9.74 |          7.32 |
| grid-row-locked-after-placed    | width           |   5,451 |   8,618 |    21,364 |    72,362 |  **8.40** |            11,986 |            9.13 |          6.55 |
| grid-row-locked-span2           | new             |   7,858 |  14,230 |    39,773 |   141,805 |  **9.96** |            13,341 |            8.32 |          8.32 |
| grid-row-locked-span2           | relayout        |   6,705 |  13,076 |    38,617 |   140,649 | **10.76** |            12,255 |            8.96 |          9.79 |
| grid-row-locked-span2           | width           |   7,587 |  13,961 |    39,483 |   141,510 | **10.14** |            13,093 |            8.45 |          8.48 |
| grid-rows-auto                  | new             |   4,789 |   4,761 |     4,753 |     4,751 |      1.00 |            13,390 |            8.84 |          1.12 |
| grid-rows-auto                  | relayout        |   3,628 |   3,604 |     3,597 |     3,596 |      1.00 |            12,302 |            9.53 |          1.02 |
| grid-rows-auto                  | width           |   4,460 |   4,440 |     4,434 |     4,433 |      1.00 |            13,065 |            9.04 |          1.12 |
| grid-rows-auto-stretched        | new             |   4,532 |   4,502 |     4,495 |     4,492 |      1.00 |            13,121 |            9.00 |          0.99 |
| grid-rows-auto-stretched        | relayout        |   3,399 |   3,373 |     3,362 |     3,360 |      1.00 |            12,089 |            9.68 |          1.15 |
| grid-rows-auto-stretched        | width           |   4,208 |   4,186 |     4,176 |     4,174 |      1.00 |            12,834 |            9.18 |          1.13 |
| grid-rows-fr                    | new             |   4,412 |   4,380 |     4,371 |     4,369 |      1.00 |            12,981 |            9.09 |          1.45 |
| grid-rows-fr                    | relayout        |   3,256 |   3,229 |     3,221 |     3,220 |      1.00 |            11,902 |            9.82 |          1.28 |
| grid-rows-fr                    | width           |   4,042 |   4,019 |     4,012 |     4,011 |      1.00 |            12,629 |            9.31 |          1.10 |
| grid-rows-points                | new             |   3,252 |   3,225 |     3,218 |     3,216 |      1.00 |            11,808 |            9.89 |          1.03 |
| grid-rows-points                | relayout        |   2,473 |   2,452 |     2,446 |     2,445 |      1.00 |            11,086 |           10.47 |          1.04 |
| grid-rows-points                | width           |   2,863 |   2,845 |     2,839 |     2,838 |      1.00 |            11,442 |           10.18 |          1.12 |
| grid-span-10-of-10              | new             |   4,425 |   4,395 |     4,387 |     4,384 |      1.00 |            12,463 |            9.42 |          0.94 |
| grid-span-10-of-10              | relayout        |   3,648 |   3,619 |     3,610 |     3,608 |      1.00 |            11,750 |            9.94 |          1.13 |
| grid-span-10-of-10              | width           |   4,482 |   4,456 |     4,447 |     4,445 |      1.00 |            12,513 |            9.39 |          1.05 |
| grid-span-16                    | new             |   4,743 |   4,698 |     4,686 |     4,683 |      1.00 |            12,766 |            9.22 |          0.96 |
| grid-span-16                    | relayout        |   3,968 |   3,923 |     3,910 |     3,907 |      1.00 |            12,053 |            9.71 |          1.15 |
| grid-span-16                    | width           |   4,802 |   4,759 |     4,747 |     4,744 |      1.00 |            12,817 |            9.19 |          1.01 |
| grid-span-intrinsic             | new             |   7,197 |   7,010 |     6,983 |     6,997 |      1.00 |            16,487 |            7.37 |          1.22 |
| grid-span-intrinsic             | relayout        |   6,430 |   6,236 |     6,208 |     6,222 |      1.00 |            15,971 |            7.57 |          1.43 |
| grid-span-intrinsic             | width           |   6,427 |   6,235 |     6,207 |     6,222 |      1.00 |            15,971 |            7.57 |          1.43 |
| grid-span-quarter               | new             |   6,388 |  10,167 |    25,114 |    84,842 |  **8.34** |            18,258 |           10.84 |          7.64 |
| grid-span-quarter               | relayout        |   5,231 |   9,010 |    23,956 |    83,684 |  **9.29** |            17,170 |           11.46 |          8.88 |
| grid-span-quarter               | width           |   6,064 |   9,846 |    24,793 |    84,521 |  **8.58** |            17,933 |           11.02 |          7.85 |
| lanes-10                        | new             |  10,673 |  10,630 |    10,619 |    10,616 |      1.00 |            11,898 |            1.00 |          0.99 |
| lanes-10                        | relayout        |   9,492 |   9,455 |     9,445 |     9,443 |      1.00 |            10,787 |            1.00 |          1.01 |
| lanes-10                        | width           |  10,279 |  10,245 |    10,236 |    10,234 |      1.00 |            11,514 |            1.00 |          0.96 |
| lanes-absolute                  | new             |   1,843 |   1,821 |     1,815 |     1,814 |      1.00 |             2,179 |            1.00 |          1.76 |
| lanes-absolute                  | relayout        |   1,074 |   1,052 |     1,047 |     1,045 |      0.99 |             1,464 |            1.00 |          2.33 |
| lanes-absolute                  | width           |   1,070 |   1,051 |     1,047 |     1,045 |      0.99 |             1,463 |            1.00 |          2.61 |
| lanes-autofill                  | new             |  32,559 | 122,699 |   483,407 |         - |         - |           123,006 |               - |             - |
| lanes-autofill                  | relayout        |  31,780 | 121,928 |   482,637 |         - |         - |           122,298 |               - |             - |
| lanes-autofill                  | width           |  29,013 | 110,910 |   438,620 |         - |         - |           111,282 |               - |             - |
| lanes-baseline                  | new             |  10,902 |  10,842 |    10,827 |    10,823 |      1.00 |            11,967 |            1.00 |          0.99 |
| lanes-baseline                  | relayout        |   9,724 |   9,670 |     9,654 |     9,650 |      1.00 |            10,858 |            1.00 |          0.99 |
| lanes-baseline                  | width           |  10,511 |  10,460 |    10,445 |    10,441 |      1.00 |            11,586 |            1.00 |          1.01 |
| lanes-n-columns                 | new             |  32,475 | 122,616 |   483,324 |         - |         - |           122,922 |               - |             - |
| lanes-n-columns                 | relayout        |  31,698 | 121,844 |   482,553 |         - |         - |           122,215 |               - |             - |
| lanes-n-columns                 | width           |  31,695 | 121,843 |   482,553 |         - |         - |           122,214 |               - |             - |
| lanes-n-columns-auto            | new             | 246,921 | 979,060 | 3,907,790 |         - |         - |         1,082,358 |               - |             - |
| lanes-n-columns-auto            | relayout        | 244,277 | 971,921 | 3,882,653 |         - |         - |         1,073,295 |               - |             - |
| lanes-n-columns-auto            | width           | 245,085 | 972,731 | 3,883,443 |         - |         - |         1,074,071 |               - |             - |
| lanes-n-columns-span            | new             |  18,679 | 142,595 | 1,777,109 |         - |         - |           148,190 |               - |             - |
| lanes-n-columns-span            | relayout        |  17,912 | 141,830 | 1,776,354 |         - |         - |           147,490 |               - |             - |
| lanes-n-columns-span            | width           |  18,700 | 142,618 | 1,777,145 |         - |         - |           148,215 |               - |             - |
| lanes-named-areas               | new             |  32,451 | 122,601 |   483,311 |         - |         - |           122,906 |               - |             - |
| lanes-named-areas               | relayout        |  31,684 | 121,832 |   482,541 |         - |         - |           122,201 |               - |             - |
| lanes-named-areas               | width           |  31,681 | 121,832 |   482,541 |         - |         - |           122,201 |               - |             - |
| lanes-order-shuffled            | new             |  10,830 |  10,810 |    10,819 |    10,866 |      1.01 |            11,898 |            1.00 |          1.08 |
| lanes-order-shuffled            | relayout        |   9,641 |   9,633 |     9,645 |     9,693 |      1.01 |            10,787 |            1.00 |          1.15 |
| lanes-order-shuffled            | width           |  10,428 |  10,423 |    10,436 |    10,483 |      1.01 |            11,514 |            1.00 |          1.20 |
| lanes-span-intrinsic            | new             | 234,708 | 236,733 |   240,375 |   242,215 |      1.02 |           317,311 |            1.02 |          1.08 |
| lanes-span-intrinsic            | relayout        | 232,993 | 235,011 |   238,652 |   240,492 |      1.02 |           315,607 |            1.02 |          1.06 |
| lanes-span-intrinsic            | width           | 232,983 | 235,008 |   238,651 |   240,491 |      1.02 |           315,604 |            1.02 |          1.13 |
| op-clone-layout                 | clone           |       4 |       1 |         1 |         1 |      0.54 |                 1 |            0.56 |          0.63 |
| op-clone-layout                 | clone-new-width |   1,832 |   1,821 |     1,818 |     1,818 |      1.00 |             2,350 |            1.01 |          1.15 |
| op-clone-one-item               | clone-one-item  |   1,826 |   1,816 |     1,813 |     1,812 |      1.00 |                 3 |            0.30 |          1.18 |
| op-config-errata                | config-errata   |   1,874 |   1,868 |     1,867 |     1,866 |      1.00 |             2,203 |            1.00 |          1.35 |
| op-config-scale                 | config-scale    |   1,841 |   1,834 |     1,833 |     1,832 |      1.00 |             2,276 |            1.00 |          1.30 |
| op-free-recursive               | free-recursive  |     718 |   1,014 |     2,164 |     6,669 |  **6.58** |               983 |            6.76 |          8.88 |
| op-insert-back                  | insert-back     |     131 |     126 |       125 |       124 |      0.98 |                99 |            0.98 |          0.79 |
| op-insert-front                 | insert-front    |     254 |     530 |     1,654 |     6,154 | **11.60** |               504 |           12.16 |         15.84 |
| op-remove-all                   | remove-all      |     278 |     275 |       274 |       274 |      1.00 |               231 |            1.02 |          1.65 |
| op-remove-back                  | remove-back     |     825 |   2,229 |     7,853 |    30,353 | **13.62** |             2,182 |           13.89 |         11.48 |
| op-remove-front                 | remove-front    |     494 |     774 |     1,898 |     6,398 |  **8.27** |               730 |            8.72 |         10.62 |
| op-reorder-one                  | order-again     |   1,469 |   1,478 |     1,494 |     1,513 |      1.02 |             2,010 |            1.02 |          1.46 |
| op-reorder-one                  | order-new       |   1,475 |   1,479 |     1,495 |     1,513 |      1.02 |             2,014 |            1.01 |          1.39 |
| op-set-children-reversed        | set-children    |      32 |      30 |        30 |        30 |      0.98 |             1,912 |           15.71 |          3.82 |
| op-swap-each                    | swap-each       |   1,675 |   5,423 |    20,422 |    80,422 | **14.83** |                36 |            1.00 |         14.42 |

Sizes that failed (status 124: time limit; 134: out of memory):

- fork: lanes-autofill at 16,000 items failed with status 134
- fork: lanes-n-columns at 16,000 items failed with status 134
- fork: lanes-n-columns-auto at 16,000 items failed with status 134
- fork: lanes-n-columns-span at 16,000 items failed with status 124
- fork: lanes-named-areas at 16,000 items failed with status 134
- upstream: grid-column-locked-dense at 16,000 items failed with status 124
- upstream: grid-dense at 16,000 items failed with status 124
- upstream: lanes-autofill at 16,000 items failed with status 134
- upstream: lanes-n-columns at 16,000 items failed with status 134
- upstream: lanes-n-columns-auto at 16,000 items failed with status 134
- upstream: lanes-n-columns-span at 16,000 items failed with status 124
- upstream: lanes-named-areas at 16,000 items failed with status 134
