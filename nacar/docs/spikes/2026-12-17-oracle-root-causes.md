# History-independence oracle: root causes

> **Dated study.** Date: 2026-12-17. Base: `a0ebde63`, and a scratch merge of nine upstream pull requests that is not in `integrate`. The text is kept as written.
>
> **Overtaken:** RC-1 (a flex basis kept from an earlier layout) is fixed, see [decision 0026](../decisions/0026-flex-basis-from-the-request.md), and its reproduction in `nacar/oracle/test/HistoryTest.cpp` runs. RC-3 (the measure cache compares pixel-rounded sizes) is fixed, see [decision 0022](../decisions/0022-cache-exact-sizes.md). Also the counts, see the baseline files in `nacar/oracle/`. The line numbers refer to `a0ebde63`. RC-2 and RC-4 describe code of the pull requests that are not merged.
>
> Names such as `history-apply` and `build/...` paths are local scratch trees that were never published.

Phase A analysis on a0ebde63 (branch `history`) and on a scratch merge of
`apply` (bee7ed2b, 9 upstream PRs). No core code was changed. Phase B (fixes)
has not started and waits for the auditor.

## Method

- Build: Release, `-ffp-contract=off`, `NACAR_ORACLE=ON`, GCC 16.2.1, default
  errata. nacar never calls `YGConfigSetErrata` ([triage](2026-12-17-upstream-triage.md), configuration
  rule), so every number here uses the default errata set from
  `yoga/config/Config.h:108-115`.
- Runs: `nacar_oracle_run --seeds 10000 --magnitudes --per-seed` (flex) and
  `--grid --seeds 10000 --magnitudes --per-seed` (grid), 30 steps per seed.
- A seed fails when any step's live tree differs bit-for-bit from the fresh tree.
  A difference is visible when a rendered box edge changes its rounded pixel at
  point scale factor 1, 2 or 3; otherwise it is invisible.
- Ablations change one mechanism in a scratch copy, rebuild, and rerun the same
  seeds. Sources were restored and verified after each run.

## Counts

| Tree                        | Flex failing seeds (visible) | Grid failing seeds (visible) | Flex clusters | Grid clusters |
| --------------------------- | ---------------------------- | ---------------------------- | ------------- | ------------- |
| a0ebde63 (history)          | 3530 (2589)                  | 3744 (2756)                  | 287           | 374           |
| apply merge (history-apply) | 3624 (2682)                  | 3850 (2871)                  | 285           | 375           |

Non-finite seeds: a0ebde63 33 flex (6 visible) and 26 grid (2 visible); apply
33 flex (7 visible) and 26 grid (6 visible).

Both baselines match the recorded fingerprints: `nacar/oracle/flex-baseline.txt`
(`mismatch_steps=14334 seeds=3530`, fingerprint `312a569fe05c2df0`) and
`nacar/oracle/grid-baseline.txt` (`14929 / 3744`, `b43b89e6a9782b80`).

Seed-level transitions from a0ebde63 to apply, default errata:

- Flex: 0 seeds fixed, 94 seeds broken (pass on a0ebde63, fail on apply).
- Grid: 17 seeds fixed, 123 seeds broken.

So the apply branch as merged does not reduce failing seeds on nacar's default
configuration. It moves them: 2 width/height keys shrink and left/top keys grow.

Cluster keys: apply removes `margin.left restyle:Width` and
`width restyle:Display` (one seed each) and adds none. The largest shifts (flex,
seeds) are `width add` 134 to 113, `width none` 104 to 84, `height add` 245 to 228,
and `left none` 58 to 88, `left add` 101 to 122, `top remove` 46 to 53.

## Ablations (failing seeds, with visible seeds in brackets)

| Variant (one change from the tree named)                                           | Flex           | Grid           |
| ---------------------------------------------------------------------------------- | -------------- | -------------- |
| apply, default config                                                              | 3624 (2682)    | 3850 (2871)    |
| apply, PixelGrid.cpp at a0ebde63 (RC-2 reverted)                                   | 3552 (2608)    | 3770 (2778)    |
| apply, `isCompatibleSize` unrounded (RC-3)                                         | 3619 (not run) | 3844 (not run) |
| apply, erratum `ContentSizedPercentWidthUnresolved` cleared in both configs (RC-4) | 2593 (1415)    | 2848 (1603)    |
| apply, WebFlexBasis term dropped from the retention guard (RC-1)                   | 1814 (856)     | 2127 (1058)    |
| apply, RC-1 + RC-3                                                                 | 1798 (845)     | 2114 (1046)    |
| apply, RC-1 + min-content memo off                                                 | 1814 (856)     | 2127 (1058)    |
| apply, RC-1 + RC-4                                                                 | 1814 (856)     | 2127 (1058)    |
| a0ebde63                                                                           | 3530 (2589)    | 3744 (2756)    |
| a0ebde63, RC-1 applied                                                             | 1684 (729)     | 1995 (916)     |

Seed-level checks:

- RC-1 on a0ebde63: 1848 flex seeds fixed, 2 broken; 1759 grid fixed, 10 broken.
- RC-1 on apply: 1813 flex seeds fixed and 3 broken, so 1814 still fail.
- RC-4 on top of RC-1 changes no seed (flex transitions 0 fixed, 0 broken).
- RC-2 reverted on apply: 72 flex seeds fixed and 0 broken; 81 grid fixed and 1
  broken. Against a0ebde63, RC-2 accounts for 72 of the 94 flex regressions and
  80 of the 123 grid ones.
- Clearing the erratum alone (RC-4 on apply) is not monotonic: 1291 flex seeds
  fixed and 260 broken.

## Root causes, ranked by visible seeds

### RC-1 Stale length flex basis survives a relayout (WebFlexBasis gate)

Code (a0ebde63): `yoga/algorithm/FlexBasis.h:461-466`. The retention guard
recomputes `computedFlexBasis` only when it is undefined, or when `webFlexBasis`
is set and the container's main size is exact or the layout generation changed.
`webFlexBasis` is `hasLengthBasis && useWebFlexBasis()` (`FlexBasis.h:407-408`,
experimental flag `yoga/config/Config.h:47`, off by default). With the flag off,
a stored length basis survives every later layout until
`Node::markDirtyAndPropagate` clears it on that node and its owners
(`yoga/node/Node.cpp:462`).

Mechanism: a percentage or padding-dependent basis computed at one owner size is
reused at another. The seed-90 shape (`build/scratch-orig/min/drv.cpp`) needs all
four ingredients: a percent flex basis on a measured leaf, a 15% padding on the
root, a max height, and a first layout at a fixed width followed by an undefined
width. Removing any one of them makes live and fresh agree.

Clusters and seeds (flex): apply has `height add` 228, `top add` 215, `height
none` 167, `top none` 129, `left add` 122 among its largest keys. Under RC-1 the
top keys become `padding.left add` 69, `height none` 61, `width add` 60, `width
none` 57, `padding.top add` 55, `height add` 54. Failing seeds: 3624 to 1814 on
apply; 3530 to 1684 on a0ebde63.

Magnitude and visibility: the largest apply clusters have max deltas of 584.5 (height
add), 882.67 (top add), 609.5 (height none) and 1362 points (top none), with
the bulk visible. RC-1 removes 1826 visible seeds on apply and 1860 on a0ebde63.

Minimal repro: `HistoryOracle.DISABLED_RetainedPercentFlexBasisAfterRelayout` in
`nacar/oracle/test/HistoryTest.cpp`. Run with
`--gtest_also_run_disabled_tests`, it fails on a0ebde63 (root and child height
0 against fresh 37). The same shape fails on apply through the scratch driver
(`drv-apply`: DIFF).

Proposed fix: drop the `webFlexBasis` term from the guard, so a basis is
regenerated when the container's main size is exact or the generation changed.
This is the content of upstream PR #2020, which conflicts with the apply branch
and was not ported. Expected cost: extra flex-basis computations on relayouts
that reuse a basis today. Not measured. Needs `yogatests`, the oracle gate and
nacar's callgrind bench before Phase B. Known regressions: 2 flex and 10 grid
seeds on a0ebde63 to analyse.

### RC-4 PR #2188 is gated by the `ContentSizedPercentWidthUnresolved` erratum

Code (apply): `yoga/algorithm/FlexBasis.h:518-522` sets
`resolvesAgainstContainer` only when the erratum is absent, and
`yoga/algorithm/CalculateLayout.cpp:3494` uses the same test. The erratum is in
the default set (`yoga/config/Config.h:113`). Under nacar's default config the
new branch is dead: percentage bases and percent padding keep the old behaviour.

Clusters and seeds: clearing the erratum in both trees drops apply from 3624 to
2593 flex seeds and from 3850 to 2848 grid seeds, with visible 2682 to 1415. With
RC-1 applied, clearing the erratum changes no seed. So RC-4 is subsumed by RC-1.

Upstream #2188 states the design: without the erratum, a percentage basis is
resolved every time, and "a container with all errata ... lays out exactly as
before." Mapping: triage #2188. Proposed fix: none for the default config. Keep
the erratum default and rely on RC-1. Clearing the erratum globally changes
behaviour for other items and is not recommended without its own evaluation.

### RC-2 Position rounding is history-dependent after #2068 and #2054

Code (apply): `yoga/algorithm/PixelGrid.cpp` in commit 50a7e5af (#2068, 32 lines
changed in `roundLayoutResults`) and b1406615 (#2054). Per the commit message,
a non-text node takes its position from its rounded absolute edge, and "cached
subtrees keep their previous rounding, as before." A live tree therefore keeps
whatever rounding its cached subtree last had, while a fresh tree rounds from
scratch.

Clusters and seeds: 72 of the 94 flex seeds that newly fail on apply have a
left or top key first (`left none`, `left remeasure`, `top none`, `top add`, ...);
the other 22 have width or height keys. Reverting `PixelGrid.cpp` to a0ebde63
removes 72 flex and 81 grid failing seeds, the same 72 left/top seeds. Visible:
2682 to 2608 flex.

Magnitude: not separated per cause. The cluster lines in the per-seed output carry
the totals (`max_delta` per cluster key).

Minimal repro: not yet reduced. The oracle's `--repro-seed` shrinker is the
intended tool. Not run for this class.

Proposed fix: make cached subtrees use the same rounding a fresh tree would,
or keep the pinned-edge behaviour of #2068 without the cache dependence. Expected
cost: not measured. The #2068 tests (`tests/YGRoundingPinnedEdgeTest.cpp`) pin the
intended result, so the fix must keep them green.

Mapping: triage #2054, #2068, #2053 (measured nodes grow by a rounding step on every
pass), #2067 (pinned child off by a pixel). Upstream: react/yoga PR #2068 (OPEN,
by Pduhard per its commit message), react/yoga PR #2054 (OPEN).

### RC-3 Measure cache compares pixel-rounded sizes (#2085)

Code (a0ebde63): `yoga/algorithm/Cache.cpp:17` (`isCompatibleSize`), with
rounding at lines 31 and 34 (`roundValueToPixelGrid` on both available sizes).

Clusters and seeds: removing the rounding changes 5 flex and 6 grid seeds on
apply, and 16 flex and 13 grid seeds on top of RC-1. Visible on top of RC-1: 856
to 845 flex.

Minimal repro: none. The shape is a measure cache hit for a size less than one
pixel from the cached one; no shrinker run.

Proposed fix: compare the unrounded sizes (the X1 ablation). Expected cost:
more cache misses for near-equal sizes. Not measured.

Mapping: triage #2085 (issue, OPEN). The triage row already says "write a fix".

### RC-5 Direction flip with percent padding and a bordered leaf (pre-existing)

Found by the shrinker on seed 13 (`--repro-seed 13`, scratch copy at
`build/scratch-orig/min/repro13.cpp` in history-apply). Five ingredients are needed:
a root whose direction flips RTL then back, a child with 99% padding, a
bordered measured leaf (3 on all sides, end 0), a mid-sequence layout, and a
leaf width of 37. The driver `r13.cpp` gives node 3 width 4 (live) against 3.333
(fresh) at point scale 1.5, and the same difference on a0ebde63 (driver DIFF).
Removing any ingredient gives SAME.

Not caused by apply. Not fixed by removing the pixel compare (RC-3 driver DIFF).
Its share of the residual is not measured. No triage row or upstream match was
found (`gh issue list ... --search` for "percent padding direction" and "pixel grid
rounding cached" returned nothing). Mark as new until an upstream search finds it.

## Coverage against the 90% target

Using the four ablations above, a seed counts as explained when at least one of
them makes it pass:

- Flex on apply: 1993 of 3624 failing seeds (55.0%) are explained. Residual 1631
  seeds, of which 985 are visible.
- Grid on apply: 1925 of 3850 (50.0%) are explained. Residual 1925 seeds, 1172
  visible.

The 90% target is not reached. What stops it: after RC-1 there is no single
dominant mechanism. The residual spans 291 cluster keys, led by padding
add/move (`padding.left add` 69 seeds, `padding.top add` 55; most are invisible,
and seed 1726 is one example at 7.6e-6 points), width and height none/add (54 to
61 seeds each), and left/top none and remeasure. Two steps would close the gap:
reduce each residual seed with `--repro-seed` and group by minimal shape, and
ablate the remaining candidates. The min-content memo was already tested and
changes no seed. PR #4b792c28 (#2074) is in the merge and was not ablated; PR
#2072 is not in the merge.

## Triage and upstream mapping

| Root cause | Triage items                            | Upstream                                        | Status                       |
| ---------- | --------------------------------------- | ----------------------------------------------- | ---------------------------- |
| RC-1       | #2019 (issue), #2020 (PR), #1161, #1552 | react/yoga#2019, #2020, #1161, #1552 (all OPEN) | Fix measured; repro added    |
| RC-2       | #2054, #2068, #2053, #2067              | react/yoga#2068, #2054 (OPEN)                   | Ablated; repro not reduced   |
| RC-3       | #2085                                   | react/yoga#2085 (OPEN)                          | Ablated; repro not reduced   |
| RC-4       | #2188, #2072                            | react/yoga#2188 (OPEN)                          | Ablated; subsumed by RC-1    |
| RC-5       | none                                    | no match from search                            | New; shrunk to 5 ingredients |

PR #2072 (key cached layouts on the owner size) conflicts and is not in the apply
merge. Its ablation was not run.

## Repros and tests

- Committed: `HistoryOracle.DISABLED_RetainedPercentFlexBasisAfterRelayout`
  (RC-1), `nacar/oracle/test/HistoryTest.cpp`. Skipped by default; fails with
  `--gtest_also_run_disabled_tests`.
- Scratch only (not committed): the RC-5 shrinker output and the seed-90 and seed-13
  drivers, under `build/scratch-orig/min/`.

## Commands and evidence

- `nacar_oracle_run --seeds 10000 --magnitudes --per-seed` and `--grid ...` on
  a0ebde63 and on the apply merge, with the counts above.
- `nacar_oracle_run --trace-seed 13`, `--detail-seed 1726 --magnitudes`,
  `--repro-seed 13`.
- Ablation builds in history-apply and in history (RC-1 only), each reverted and
  verified against git (`git diff --quiet`).
- `yogatests` on a0ebde63 (Release, GCC 16.2.1): 1671 passed, 0 failed, 1 disabled
  (`YogaTest.grid_percent_items_nested_moderate`), matching the baseline.
- Oracle gate `ctest -L oracle -j 2 --no-tests=error`: 5 of 5 active tests pass
  on Release and on GCC Debug. The new repro is reported as disabled in both.
- `nacar_oracle_test --gtest_also_run_disabled_tests` on the new repro: fails on
  Release and on Debug (root and child height 0 against 37).
- `clang-format --dry-run --Werror` passes on Engine.h, Engine.cpp, Cli.cpp and
  HistoryTest.cpp.
- `-Wall -Wextra -fsyntax-only` with the project's compile flags: 0 warnings on
  the three oracle sources. Debug build: 36 compile steps, 0 warnings.
- Prettier 3.9.4, installed into `build/scratch-prettier` (not global), passes on
  this file.
