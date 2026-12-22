# Keeping a stored flex basis and repairing it

> **Dated study.** Date: 2026-12-22. Figures are those of that time.
>
> **Still valid:** why the repair was dropped, and the three trees.
>
> **Overtaken:** the engine no longer reads a basis that an earlier pass stored,
> except under an erratum
> ([percentage flex bases](../reference/percentage-flex-basis.md)).

## Question

A node keeps the flex basis its container computed, and a later layout reads it
at another size. Can the engine keep storing it, and on each use compute what a
fresh tree would have stored by then?

The stored value is not always the style value. A pass with no main size
measures the content, and later passes of the same layout keep that. A relayout
can answer that pass from a cache, so it never runs.

## Base

`integrate` `5c672834`: 14281 flex and 14887 grid mismatch steps over 10000
seeds of 30 steps.

## What was built

Each node recorded, for the current layout, which of its requests the cache had
answered. The flex basis pass used that record to run the skipped pass for an
item, or to keep the stored value.

## Figures

- Flex mismatch steps and seeds 3895 and 1658, grid 4878 and 1959.
- A chain of nodes deep enough to matter: 8.72, 14.76, 26.83 and 50.99 million
  instructions on `integrate`, 8.90, 15.12, 27.56 and 52.43 with the record
  carried down the chain.

## Why it was dropped

1. **It changed a fresh layout.** The repair ran on an item that had no stored
   basis yet (grid seed 1695). A change that is meant for live trees only has no
   erratum, so this was a change of behaviour that nothing could undo.
2. **It was quadratic.** The first form walked a chain of 500, 1000 and 2000
   nodes with 6, 24 and 96 million instructions more. Carrying the record down
   removed the growth and added code to every level.
3. **Its premise was false.** It assumed that a first layout computes every
   pass. A root with one item of `flex-basis: 32px`, laid out with no size, then
   with a height of 102, then with no size again, answers the third layout from
   a cached pass and leaves it wrong, where `integrate` was right.

## Verdict

Dropped. The basis now comes from the request
([decision](../decisions/draft-flex-basis-from-the-request.md)), which needs no
record, no walk and no comparison of layout numbers.

## Try again when

Not expected. Reading a value stored by an earlier pass is what made each repair
necessary. A repair would have to know every pass that a fresh tree runs,
including the ones that the cache skips here.

## Seeds that the replacement turns

The basis from the request changes fresh layouts, so some seeds that were clean
on `integrate` fail, or fail earlier. Figures: `e98df37d` against the
replacement, 10000 seeds of 30 steps, first failing step of each kind. Flex and
grid: `mismatch`. Extended: the ten kinds of `FailureKind`.

| Kind             | Clean before, failing after | Failing earlier        |
| ---------------- | --------------------------- | ---------------------- |
| `mismatch`       | 842, 4038, 5442, 6482, 7801 | 2066, 2088, 4030, 6637 |
| `grid`           | none                        | 754, 4262, 7635        |
| `clone-mismatch` | 5614                        | none                   |
| `clone-grid`     | 9782                        | 3831                   |
| The other six    | none                        | none                   |

An earlier comparison script for these figures left out the `dirty` kind, which
is the third of the ten. Every kind after it was read one column off: it
reported 5614 as `clone-nonfinite` and 754, 4262 and 7635 as `clone-mismatch`,
and it never compared `clone-grid`, so 9782 and 3831 were missed. Take the names
from the order of `FailureKind` in `nacar/oracle/src/Engine.h`, and check the
number of columns.

A seed counts as old behaviour when the tree that the shrinker makes from it
fails on `integrate` too. That holds for every seed above but 6637 and 7635.

With the branch `rounding-final` (`cef5c181`) merged into both sides:

- 7635, 754, 4262, 9782 and 3831 pass.
- 6637 still fails five steps earlier. Its configs set
  `PixelGridRoundingFeedsLayout`, the erratum of that branch that keeps the old
  rounding pass, which reads what an earlier pass rounded. A clean box answered
  from its cache keeps those values. `integrate` takes the same cached result at
  the same step; the box is 0 high there and 17 now, so only now do the snapped
  edges differ. Without the bit the reduced tree passes. 842 and 4030 are the
  same case.
- Flex seed 6205 appears, which `integrate` alone fails at the same step for
  another reason. A leaf measured at a width of 71 is answered with the result
  for 71.5, which snap to the same pixel at scale 1.5
  (`yoga/algorithm/Cache.cpp`). With the branch `cache-gaps` the reduced tree
  passes.
