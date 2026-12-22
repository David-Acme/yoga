# The oracle seeds that still fail

> **Dated study.** Date: 2026-12-22. Figures are those of that time.
>
> **Still valid:** the causes, their small trees and which fixes change a fresh
> layout.
>
> **Overtaken:** nothing yet. The counts fall as the branches below are merged;
> the current ones are in the baseline files of the
> [oracle](../../oracle/README.md).

## Question

What makes each remaining seed of the [oracle](../../oracle/README.md) fail, and
which open branch, if any, already fixes it?

## Answer

- Seven causes explain every failing seed. With one scratch fix for each, the
  flex, grid and extended passes report 0 failures over 10000 seeds.
- The open branches fix A, B1, C and D. Merged together they leave 0 flex seeds,
  4 grid seeds and 23 extended ones.
- No branch fixes what is left: two float residues (B2, B3), stale baselines
  (E), errata changed in place (F), a scale set to 0 in place (G), and one case
  of C under an erratum that a branch adds.
- All of what is left was fixed in scratch without changing one fresh box in
  30000 random seeds, so no erratum bit is needed.

## Base

`f250cef6`. 10000 seeds of 30 steps, Release.

| Pass                       | Failing steps | Failing seeds |
| -------------------------- | ------------: | ------------: |
| Flex                       |           161 |           105 |
| Grid                       |           189 |           100 |
| Extended, bits 16, 22 out  |             - |            73 |
| — `mismatch`               |           106 |            69 |
| — `grid`                   |            64 |            41 |
| — `clone-mismatch`         |            11 |            10 |
| — `clone-grid`             |             9 |             8 |
| Extended, as it runs today |             - |             - |
| — `mismatch`               |           334 |           220 |

"Extended" without a remark means the pass without the errata bits 16
(`PixelGridRoundingFeedsLayout`) and 22 (`CacheReusesNearbySizes`), which draws
the mask `0x283EFFFF`.

## Method

1. Each failing seed was shrunk to a small history.
2. The engine got one switch per suspected cause, read from the environment.
   With all switches off it gave the fingerprints of the base in all three
   passes.
3. Each switch ran alone over the full 10000 seeds of the three passes. The
   seeds that it fixed form the class. All switches together ran the same way.
4. Each open branch was merged into the base alone, then with the others, and
   the full passes ran again.
5. A hand-written tree for each cause ran on every branch. This matters: a
   branch can make a random seed pass only because it lays that tree out
   differently.
6. A second runner recorded only the fresh trees' boxes, to see which fixes
   change a fresh layout.

## Causes

Lines are those of the base.

| Cause                                                                                                                                                      | Place                                                                   | Flex | Grid | Extended | Wrong side | Fixed by                                   |
| ---------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------- | ---: | ---: | -------: | ---------- | ------------------------------------------ |
| **A.** Items' percentage limits resolve against the container's owner (bit 7, a default), but the cache key of the container does not hold that owner size | `CalculateLayout.cpp:2302-2306`; key in `isCachedForOwnerSize` (`2984`) |   70 |   58 |       30 | Live       | `percent-bounds-cache`                     |
| **B1.** A container reuses a result for an available size up to 0.0001 away                                                                                | `CalculateLayout.cpp:3129-3132`, `3146-3147`                            |   14 |   12 |       12 | Live       | `percent-bounds-cache`                     |
| **B2.** A kept min-content size is reused for an owner width up to 0.0001 away                                                                             | `MinContent.h:97`                                                       |    0 |    0 |        1 | Live       | None                                       |
| **B3.** A leaf answers a request with a computed size up to 0.0001 away, taken in an earlier layout                                                        | `Cache.cpp:63`, `72`                                                    |    0 |    2 |        1 | Live       | None                                       |
| **C.** The leaf cache always adds a leaf's margins as in LTR, while its layout uses the real direction                                                     | `CalculateLayout.cpp:3071`; `Style.h:847`                               |    5 |    5 |        5 | Both       | `margins`, except under its own bit 20     |
| **D.** A leaf whose width a minimum or maximum moved answers a request for the moved width with the height measured at the old one                         | `Cache.cpp:60-63`                                                       |   15 |   21 |       12 | Fresh      | `percent-bounds-cache`, `limits-remeasure` |
| **E1.** A clean container that is only measured does not lay its baseline items out, and reads the baselines of an earlier layout                          | `CalculateLayout.cpp:1235`                                              |    2 |    1 |        1 | Live       | None                                       |
| **E2.** The baseline of an item reads the measured height of its descendant, which a later measurement overwrote                                           | `Baseline.cpp:58`                                                       |    1 |    1 |        0 | Live       | None                                       |
| **E3.** A grid that is only measured lays its baseline items out, but its cached layout stays valid, so a later layout keeps the items as measured         | `grid/TrackSizing.cpp:252`                                              |    0 |    1 |        0 | Live       | None                                       |
| **F.** Errata changed in place on a config: a node compares only its own config's version, so an ancestor with another config answers from its cache       | `Cache.h:69` (`isCacheStale`)                                           |    0 |    0 |        9 | Live       | None                                       |
| **G.** A scale set to 0 in place: rounding writes public values only when the scale is not 0, so the node keeps the ones rounded at the old scale          | `PixelGrid.cpp:280`                                                     |    0 |    0 |        8 | Live       | None                                       |

A seed can fail for two causes, so the columns do not add up to the totals: two
switches fix it alone, or it needs both, as grid 4733, which no column counts.
The seeds are [listed below](#seeds).

A minimum above a maximum looked like one more cause, because giving the minimum
priority fixes 10 flex, 16 grid and 2 extended seeds. It is not: A, B, C or D
also explains each of them.

## Proof

Failing steps and seeds with only that cause fixed. "Extended" is `mismatch`.

| Fixed          | Flex      | Grid      | Extended | New seeds          |
| -------------- | --------- | --------- | -------- | ------------------ |
| None           | 161 / 105 | 189 / 100 | 106 / 69 |                    |
| A              | 53 / 35   | 82 / 42   | 65 / 41  | None               |
| B1, B2         | 140 / 91  | 168 / 88  | 92 / 57  | None               |
| B3 (rules off) | 130 / 86  | 129 / 73  | 80 / 55  | None               |
| C              | 153 / 100 | 176 / 95  | 101 / 65 | None               |
| D              | 137 / 90  | 141 / 79  | 86 / 59  | Extended 3449 (B3) |
| E1, E2, E3     | 157 / 102 | 186 / 97  | 105 / 68 | None               |
| F              | 161 / 105 | 189 / 100 | 86 / 60  | None               |
| G              | 161 / 105 | 189 / 100 | 97 / 61  | None               |
| All            | 0 / 0     | 0 / 0     | 0 / 0    | None               |

With all of them fixed, the `grid`, `clone-mismatch` and `clone-grid` classes of
the extended pass are 0 too, and so is the pass that draws no errata at all.

- Turning the two leaf rules off (B3) also fixes the seeds of C and D, since
  both go through those rules. Only grid 2050 and 3917 and extended 4246 need
  it.
- Grid 4733 needs both A and C.
- The D fix makes extended seed 3449 fail: D had hidden a B3 residue there.

## Small trees

Yoga's live and fresh results at the base, and Chrome 159.0.8154.112 on the same
boxes. A leaf is written as its text's width and line height.

| Cause | Tree and history                                                                                                                  | Live                | Fresh     | Chrome    |
| ----- | --------------------------------------------------------------------------------------------------------------------------------- | ------------------- | --------- | --------- |
| A     | root{height 43} > {min-height 88%}; owner height 436, then none                                                                   | height 384          | 38        | 37.83     |
| A     | root{width 40} > {content-box, min-height 20, padding-top 50%}; owner width 400, then 200                                         | height 220          | 120       | 40        |
| B1    | root{height 65} > {flex-shrink 1, aspect-ratio 1} > {flex-basis 69, padding-top 11%}; no size, then width 314                     | padding 7.1499996   | 7.1500015 | -         |
| C     | row-reverse > leaf 50x13{margin-right 0, margin-start 1, margin-horizontal 7, margin-top auto}; LTR, RTL, then RTL with height 77 | root 51, leaf 50x13 | 44, 43x26 | 58, 50x13 |
| D     | row > leaf 44x13{min-width 47}; no width, then 40                                                                                 | height 13           | 26        | 13        |
| D     | row{max-width 16} > leaf 44x7{min-width 33}; height 325, then none                                                                | height 14           | 21        | 14        |
| E1    | column > row-reverse{padding-top 4} > {align-self baseline} > {margin-right 5, padding-top 58%}; owner height none, then 3        | row 4 high          | 7         | 6.89      |
| E2    | row{align-items baseline, padding-top 67%} > {} > leaf 74x3{padding-top 18%}, and an empty item; 412x69, then 394x155             | top of the item 335 | 277       | 277.28    |
| F     | root{height 40} > {height 20} > {min-height 50%}, with errata none; then bit 7 set on the config of the two inner nodes           | height 10           | 20        | -         |
| G     | root{scale 0, border-left 1} > {scale 1.25}; then that scale set to 0                                                             | left 0.8            | 1         | -         |

- In the second A tree the fresh 120 is the old behaviour that bit 7 keeps on
  purpose. The defect is only that the live tree gives 220.
- D is the one cause where only the fresh tree is wrong. The reuse happens inside
  one layout, so a fix changes fresh layouts. The two branches that fix it keep
  the old result under errata of their own, 22 and 28.
- C is wrong on both sides at the base. With `margins` both give Chrome's 58.
- B2, B3 and E3 have no hand-written tree. Their shrunk histories (extended
  1162, grid 2050, grid 9531) were run on the branches instead.

## Branches

Failing steps and seeds with one branch merged into the base. The last column
comes from the small trees and shrunk histories, not from the counts.

| Branch                            | Flex      | Grid      | Extended `mismatch` | Causes fixed                                |
| --------------------------------- | --------- | --------- | ------------------- | ------------------------------------------- |
| `percent-bounds-cache` `7bf293ee` | 11 / 7    | 15 / 10   | 35 / 21             | A, B1, D                                    |
| `margins` `60b9a2ae`              | 154 / 100 | 189 / 98  | 110 / 73            | C                                           |
| `limits-remeasure` `0b69676f`     | 146 / 94  | 131 / 73  | 93 / 61             | D                                           |
| `bounds` `a0ecdb47`               | 152 / 98  | 147 / 84  | 101 / 68            | None; it hides A to D where min is over max |
| `baseline` `62904021`             | 157 / 102 | 192 / 101 | 105 / 68            | None                                        |
| `auto-minimum` `8a4e28a6`         | 161 / 105 | 189 / 100 | 107 / 71            | None                                        |
| `absolute-auto-size` `13c63237`   | 167 / 109 | 184 / 95  | 110 / 70            | None                                        |
| `nan-fixes` `42a4899e`            | 160 / 104 | 189 / 100 | 108 / 70            | None                                        |
| `clone-contents` `6cc1f5b9`       | 161 / 105 | 189 / 100 | 106 / 69            | None; the same fingerprints as the base     |
| `grid-item-edges` `c54e19b2`      | 161 / 105 | 189 / 100 | 106 / 69            | None; the same fingerprints as the base     |
| core refactor `b1a06fcc`          | 161 / 105 | 189 / 100 | 106 / 69            | None; other fingerprints, see below         |

`baseline` changes which item gives a baseline. It makes three flex seeds pass
and not one of the E trees.

Merged together:

| Set                                                                                                                     | Flex | Grid  | Extended `mismatch` |
| ----------------------------------------------------------------------------------------------------------------------- | ---- | ----- | ------------------- |
| `percent-bounds-cache`, `margins`, `baseline`, `limits-remeasure` (holds `bounds`), `grid-item-edges`, `clone-contents` | 0    | 4 / 4 | 41 / 23             |
| Those and `absolute-auto-size`, `auto-minimum`, `nan-fixes`                                                             | 0    | 4 / 4 | 40 / 23             |
| Those and the core refactor                                                                                             | 0    | 4 / 4 | 40 / 23             |

The first set merges with conflicts only in enums and neighbouring lines, plus
small changes where two branches changed one signature. The second needed three
conflicts in the engine resolved by hand (`nan-fixes`, the cross size of
`max-content`), so its figures depend on that resolution.

The first set leaves grid 2050 (B3), 9640 (E1), 2391 and 4823 (E2), and these
extended seeds: 236 1102 2088 3969 4726 6214 7515 (G); 565 1164 1766 2332 3575
3961 4076 4319 5269 5504 8085 (F); 1162 (B2); 4246 6472 9936 (B3); 8634 (C).
Grid 2391 and extended 1766, 3575, 4076 and 9936 pass at the base.

E3 is still there too, although no random seed shows it any more: the shrunk
history of grid 9531 fails on every branch and on the first set.

## What no branch fixes

Each fix was tried on top of the first set, over the full three passes. "Fresh"
is the number of seeds, of 10000 in each of the three passes, in which a box of
a fresh tree changed. "Calls" is the change in calls of the measure functions
over the three passes, of 1161432.

| Fix                                                                            | Causes         | Seeds left, grid | Seeds left, extended | Fresh | Calls |
| ------------------------------------------------------------------------------ | -------------- | ---------------: | -------------------: | ----: | ----: |
| None                                                                           |                |                4 |                   23 |       |       |
| A kept min-content size holds for exactly its owner width                      | B2             |                4 |                   22 |     0 |   +22 |
| A leaf's entry of an earlier layout answers only exactly, with its own margins | B3, C (bit 20) |                3 |                   19 |     0 |  +212 |
| A measured container lays its baseline items out and drops kept layouts        | E1, E3         |                3 |                   23 |     0 |   +10 |
| Baselines read the laid out heights below a kept layout                        | E2             |                2 |                   23 |     0 |     0 |
| Errata changed in place mark the nodes that use them                           | F              |                4 |                   12 |     0 |   +27 |
| Rounding at scale 0 writes the unrounded values                                | G              |                4 |                   16 |     0 |     0 |
| All of them                                                                    | All            |                0 |                    0 |     0 |  +271 |

Flex is 0 in every row. The small trees and the shrunk histories of every cause
pass with all of them.

### One idea for B3, C and E

A fresh tree has no result of an earlier layout. So a rule that treats only such
results differently cannot change a fresh layout. A node needs one bit per cache
entry, "stored or used in this layout", which is cleared when the node is first
visited in a layout. It has nine entries and the generation already.

### B3, and C under bit 20

The 0.0001 of the two leaf rules cannot simply go. An exact comparison was tried
and changed 6 flex and 5 grid seeds in a fresh tree, by up to 22 points: a text
one float narrower than its line wraps again.

Look first among the entries of this layout, with the tolerance. Then look among
the older ones without it. For the older ones, add the margins in the direction
in which the leaf is laid out. `Node::marginForAxis` of `margins` gives the
left-to-right sum when `LogicalMarginsUseContainerDirection` (bit 20) is set.
Using the right sum for every entry changed 178 fresh seeds that draw bit 20.

### E1 and E3

Drop `node->isDirty()` from `needsLayoutForBaseline`, and call
`invalidateOwnerLayouts` after a measurement laid an item out, in
`distributeFreeSpaceSecondPass` and in `shimBaselineAlignedItems`.

- It must keep the layouts stored or used in this layout. Without that, rows
  nested in each other by their baselines cost much more, see the table.
- It must not ask whether the item was visited. A leaf can answer a layout from
  a measurement entry, which changes its public size without a visit. A version
  with that test left 0 random seeds and still failed the history of grid 9531.

Instructions of 200 layouts of baseline rows nested in each other, with one
dirty leaf:

| Nested in | Depth | Now, millions | Every kept or new layout dropped | Only kept layouts dropped |
| --------- | ----: | ------------: | -------------------------------: | ------------------------: |
| Flex      |     5 |          99.8 |                           +28.5% |                     -2.1% |
| Flex      |    10 |         482.4 |                          +124.7% |                    +14.4% |
| Flex      |    15 |        1963.4 |                          +245.6% |                    +42.6% |
| Grid      |     5 |         237.0 |                           +41.1% |                     +0.9% |
| Grid      |    10 |         538.3 |                           +42.7% |                     +1.4% |
| Grid      |    15 |         845.5 |                           +43.4% |                     +1.8% |

The rows already grow faster than their depth today. The numbers of measure
calls do not change.

### E2, F and G

- **E2.** When an entry of an earlier layout answers a node, mark the node.
  `calculateBaseline` then reads the laid out height, not the measured one, of
  the nodes below it. Reading the laid out height everywhere is simpler and
  changed one fresh grid seed (4008) by 80 points. In its small tree a text goes
  from 4 to 6, and Chrome puts it at 2.31, so neither is right.
- **F.** Count changes of errata as `RoundingEpoch.h` counts those of the scale.
  When the count moved, walk the tree once and mark dirty each node whose
  config changed. The walk runs only after such a change.
- **G.** Write the unrounded position and size when the scale is 0. Only nodes
  with rounding off pay, with four comparisons each.

## How the extended pass should report

The pass draws random subsets of the errata. Two of the drawn bits keep, on
purpose, a behaviour that depends on the history, so their failures are not
defects. With every cause above fixed:

| Errata drawn                                         | Seeds that fail |
| ---------------------------------------------------- | --------------: |
| As today                                             |             189 |
| Without bit 22                                       |             134 |
| Without bit 16                                       |              55 |
| Without both                                         |               0 |
| Without both, with every bit that the branches add   |               0 |
| The same, with bit 24 (`FlexBasisKeptBetweenPasses`) |             764 |
| Bit 16 alone                                         |             149 |
| Bit 22 alone                                         |              43 |
| Bit 24 alone                                         |             734 |
| Each other bit alone, 0 to 30                        |               0 |
| No bit                                               |               0 |

So at the base the 220 failing `mismatch` seeds hold 69 real ones, and a new
defect of three seeds would look like noise. Bit 24 depends on history as well,
and no pass draws it today.

Recommendation:

1. Name the set of errata whose layouts depend on history in one constant, by
   their enum names: 16, 22 and 24. Compute the mask of the pass as every flag
   of the enum except those. The mask is a hand-written number today, and it
   misses bits 23, 25, 26, 28 and 30, which the branches add.
2. `ExtendedPass` draws that mask and compares as now. Its ceilings fall to 0 as
   the fixes land, and then any failure is a defect.
3. A second test runs the same seeds with the three bits drawn too. It fails on
   an assert, a crash, a non-finite value, a dirty node or a changed original of
   a clone. It prints the steps and seeds of `mismatch` and `grid` as expected
   and does not compare them.

Options that lose:

- **One pass that marks the seeds that drew such a bit.** A seed draws three
  configs, and each bit is set in half of them. Only one seed in 64 would draw
  neither 16 nor 22, so almost none would be checked.
- **A ceiling on the mixed count, as today.** A fix and a new defect cancel out.
- **Never drawing the three bits.** Nothing would run the old behaviours on
  random trees.

The cost is one more extended run.

## Not confirmed

- Whether the scratch rules keep their promise outside the random trees. The
  order of the entries inside one layout can differ between a live and a fresh
  tree, and with the tolerance the first match wins. No seed showed it.
- The cost of one more bit per cache entry on the benchmark scenarios. Only
  measure calls and nested baselines were counted.
- What the core refactor changes. Its fingerprints differ from the base with the
  same counts, and its scratch merge holds other branches too.
- The figures of `nan-fixes` in the second and third set depend on conflicts
  resolved by hand.
- The branches as they are now. The commits in the table are those tested; some
  have moved since.
- Chrome has no counterpart for F and G, which change settings of the engine.

## Seeds

The seeds that fail at the base, by the switch that fixes them. A seed fixed by
two switches is in both rows.

### Flex

| Cause | Number | Seeds                                                                                                                                                                                                                                                                                                                                               |
| ----- | -----: | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| A     |     70 | 63 239 323 603 795 876 977 988 994 1029 1215 1557 1762 1911 1941 2169 2229 2575 3007 3057 3212 3220 3254 3659 4317 4369 4376 4416 4471 4593 4605 4717 4910 5047 5140 5170 5424 5983 6037 6116 6131 6196 6206 6250 6487 6719 6800 6860 6923 7215 7385 7395 7590 7609 7648 8092 8372 8458 8606 8679 8694 8727 9167 9214 9218 9227 9260 9314 9621 9863 |
| B1    |     14 | 12 323 2538 3139 3529 3757 4249 4437 5785 5851 7092 9672 9696 9787                                                                                                                                                                                                                                                                                  |
| C     |      5 | 1291 1751 3296 4733 8074                                                                                                                                                                                                                                                                                                                            |
| D     |     15 | 822 1751 2218 3082 3226 3406 3888 3913 5969 6744 7119 7405 8869 9125 9618                                                                                                                                                                                                                                                                           |
| E1    |      2 | 3401 6604                                                                                                                                                                                                                                                                                                                                           |
| E2    |      1 | 8766                                                                                                                                                                                                                                                                                                                                                |

### Grid

| Cause   | Number | Seeds                                                                                                                                                                                                                                                                                 |
| ------- | -----: | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| A       |     58 | 64 68 112 323 359 861 928 954 977 994 1486 1799 2035 2036 2169 2229 2468 2575 2804 3057 3216 3254 3659 3847 3973 4369 4471 4605 4769 4855 4910 5009 5047 5126 5487 6037 6206 6250 6312 7093 7229 7284 7383 7648 7649 7956 8119 8397 8458 8459 8714 8727 8870 8885 8958 9227 9520 9863 |
| B1      |     12 | 12 323 566 3529 3569 4437 5724 5785 6537 8146 8498 9496                                                                                                                                                                                                                               |
| B3      |      2 | 2050 3917                                                                                                                                                                                                                                                                             |
| C       |      5 | 1291 3296 5260 5700 8074                                                                                                                                                                                                                                                              |
| D       |     21 | 17 1694 2126 3226 3406 4748 5260 5643 5969 6458 6594 6611 6744 7405 7964 8740 8869 9125 9730 9742 9779                                                                                                                                                                                |
| E1      |      1 | 9640                                                                                                                                                                                                                                                                                  |
| E2      |      1 | 4823                                                                                                                                                                                                                                                                                  |
| E3      |      1 | 9531                                                                                                                                                                                                                                                                                  |
| A and C |      1 | 4733                                                                                                                                                                                                                                                                                  |

### Extended

| Cause | Number | Seeds                                                                                                                                                |
| ----- | -----: | ---------------------------------------------------------------------------------------------------------------------------------------------------- |
| A     |     30 | 601 1029 1821 1849 1885 2130 2457 2629 2818 3018 3183 3482 3721 4291 4312 4871 5147 5568 5713 5717 6324 6716 7058 7506 7656 7992 8085 8539 8810 8888 |
| B1    |     12 | 1306 2971 3121 4700 4754 5764 5849 7028 7141 7326 7656 7763                                                                                          |
| B2    |      1 | 1162                                                                                                                                                 |
| B3    |      1 | 4246                                                                                                                                                 |
| C     |      5 | 1446 2894 8634 8738 9848                                                                                                                             |
| D     |     12 | 102 1446 2745 2807 2894 6472 7079 7457 9239 9290 9781 9848                                                                                           |
| E1    |      1 | 7623                                                                                                                                                 |
| F     |      9 | 565 1164 2332 3121 3961 4319 5269 5504 8888                                                                                                          |
| G     |      8 | 236 1102 2088 3969 4726 6214 7515 9266                                                                                                               |
