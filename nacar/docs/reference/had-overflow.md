# Overflow

`YGNodeLayoutGetHadOverflow` says whether the content of a node did not fit in
the layout the node holds. A live tree reports what a new tree with the same
styles reports, with the [exceptions below](#where-a-live-tree-can-differ).

## Who sets the flag

Only the passes that lay a node out write it, so it goes with the node's boxes.
A pass that only measures neither sets nor clears it. Such a layout pass clears
the flag first and then sets it if

- a flex line has items that do not fit its main size
  ([rounding](#flex-line-overflow-and-float-rounding) aside);
- the grid tracks are larger than the content box; or
- an item of the node has the flag.

A node with a measure function never has it: it is cleared by whichever pass
runs, because a measurement can answer the layout of such a node.

`FixFlexBasisFitContent` does not change any of this.

## Items

A container collects the flags of its items, which are its children in flow. It
does so after their last layout, since stretching an item and aligning flex lines
can lay it out again. The rule is the same for flex, grid and grid lanes.

| Child                | What happens to its flag                                                                |
| -------------------- | --------------------------------------------------------------------------------------- |
| In flow              | The container takes it                                                                  |
| `position: absolute` | It stays the child's own                                                                |
| `display: none`      | The child and its subtree report `false`                                                |
| `display: contents`  | The child has no box and reports `false`; its children are items of the container above |

Grid lanes reports only what its items report. It does not check its own tracks.

## What a node reports

| Node                                          | Flag                                    |
| --------------------------------------------- | --------------------------------------- |
| Never laid out                                | `false`                                 |
| With a measure function                       | `false`                                 |
| Without children, not a grid                  | `false`                                 |
| Measured since its last layout                | That of its last layout                 |
| Clean, under a layout answered from the cache | That of its last layout, like its boxes |
| In a clone, before the clone is laid out      | That of the node it was copied from     |

## Where a live tree can differ

The oracle counts these layouts, outside its fingerprint, in `overflow_steps`
and `overflow_seeds` of each [baseline](../../oracle/README.md). A container that
does not report the overflow of an item is counted in `silent_steps`, which is 0.

On 2026-12-22, with 10,000 seeds in each pass:

| Seeds                                                           | Why the flag differs                                                                                                                                                                                                                      |
| --------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Flex 1823; extended 3966, 6131                                  | A `StretchFit` or `FitContent` request reuses a size that differs by float residue ([decision 0022](../decisions/0022-cache-exact-sizes.md)). Pixel rounding gives the same boxes, and the overflow check reads the sizes before rounding |
| Flex and grid 8074; extended 1162, 2457, 2818, 3721, 4312, 7058 | The boxes differ at the same step                                                                                                                                                                                                         |
| Extended 3570, 5789                                             | The erratum `CacheReusesNearbySizes` of the seed reuses nearby sizes                                                                                                                                                                      |

## Flex line overflow and float rounding

A flex line whose items fit but whose float sum exceeds the line by rounding does
not count as overflow.

A line with slightly negative free space is checked again: the items' final
sizes, margins and gaps are summed in double. A deficit of at most one float
step per item plus one triggers the check, and only an excess over one step is
reported. A larger deficit is always reported.

## Source

- [Decision](../decisions/draft-overflow-from-layout-passes.md).
- Tests: `tests/YGHadOverflowTest.cpp`.
