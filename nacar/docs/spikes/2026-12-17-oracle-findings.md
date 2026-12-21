# History-independence oracle: findings

> **Dated study.** Date: 2026-12-17. Base: the history-independence oracle before its merge (`d217d7e1`), with the draw-order fix (`a3039e06`) noted where it applies. The text is kept as written. Machine details were removed on 2026-12-21.
>
> **Still valid:** the method, the root cause of the grid divergence between compilers, the comparison with v3.2.2, and the ten v3.2.2 reproductions that do not reproduce alone.
>
> **Overtaken:** the counts. The `display: none` fix (`5d9aa7db`) lowered them. The current counts live in the baseline files in `nacar/oracle/`; see the [oracle README](../../oracle/README.md).
>
> `src/...` paths are relative to `nacar/oracle/`.

Scope: Yoga C API only. Each run compares, after every layout of a seeded scenario, the live tree with a fresh tree built from the same final state (bit patterns of left, top, width, height, padding, border, margin). 10000 seeds x 30 steps per pass. Scale factors 1, 1.5, 2, 2.625, 3; RTL and LTR; absolute positioning; gap; aspect ratio; min/max; points, percent and auto; pure measure functions; display none and contents; insert, remove and move.

Method notes: mismatch steps count every failing step; one seed can contribute several failing steps because a stale value can persist. Seeds are counted once, by their first failing key. Cluster seed counts therefore sum to the failing-seed totals.

## Summary per class

| Run         | Build                         | Seeds |  Steps | Mismatch steps (seeds) | Non-finite steps (seeds) | Assert | Crash (ASan/UBSan) | Model | Nondeterministic | Fingerprint        | Time per 1000 seeds |
| ----------- | ----------------------------- | ----: | -----: | ---------------------: | -----------------------: | -----: | -----------------: | ----: | ---------------: | ------------------ | ------------------: |
| nacar flex  | GCC 16 Release                | 10000 | 300000 |           14334 (3530) |                  64 (33) |      0 |                  0 |     0 |                0 | `312a569fe05c2df0` |              0.79 s |
| nacar flex  | Clang 23 Release              | 10000 | 300000 |           14334 (3530) |                  64 (33) |      0 |                  0 |     0 |                0 | `312a569fe05c2df0` |              0.85 s |
| nacar flex  | GCC 16 Debug                  | 10000 | 300000 |           14334 (3530) |                  64 (33) |      0 |                  0 |     0 |                0 | `312a569fe05c2df0` |              6.48 s |
| nacar flex  | Clang 23 ASan+UBSan, isolated | 10000 | 300000 |           14334 (3530) |                  64 (33) |      0 |                  0 |     0 |                0 | `312a569fe05c2df0` |             14.40 s |
| nacar grid  | GCC 16 Release                | 10000 | 300000 |           14913 (3748) |                  48 (26) |      0 |                  0 |     0 |                0 | `716e008103ea6300` |              1.00 s |
| nacar grid  | Clang 23 Release              | 10000 | 300000 |           14929 (3744) |                  48 (26) |      0 |                  0 |     0 |                0 | `b43b89e6a9782b80` |              1.01 s |
| nacar grid  | GCC 16 Debug                  | 10000 | 300000 |           14913 (3748) |                  48 (26) |      0 |                  0 |     0 |                0 | `716e008103ea6300` |              8.12 s |
| nacar grid  | Clang 23 ASan+UBSan, isolated | 10000 | 300000 |           14929 (3744) |                  48 (26) |      0 |                  0 |     0 |                0 | `b43b89e6a9782b80` |             16.13 s |
| v3.2.2 flex | GCC 16 Release                | 10000 | 300000 |           30639 (6512) |               4563 (718) |      0 |                  0 |     0 |                0 | `20ec5d7093924328` |              0.78 s |
| v3.2.2 flex | Clang 23 ASan+UBSan, isolated | 10000 | 300000 |           30639 (6512) |               4563 (718) |      0 |                  0 |     0 |                0 | `20ec5d7093924328` |             14.43 s |

v3.2.2 has no grid API, so its grid pass is not applicable (`--grid` exits with an error). Timings are wall times on a shared, loaded machine, so treat them as upper bounds. The ASan runs fork each seed, which accounts for most of their extra time.

## Clusters by property and operation

A cluster is a failing key: `mismatch <field> <operation>`, or `nonfinite <origin> <field> <operation>`. `live-only` means the live tree is NaN or infinite and the fresh tree is finite: a history-dependent NaN. `both` means both trees are non-finite. Operation labels `restyle:<Property>` name the restyled property.

### nacar flex pass (this branch)

Mismatch clusters: 287 (3530 seeds). Non-finite clusters: 8 (33 seeds).

By field (mismatch seeds): height 1059, top 744, width 554, left 434, padding.left 210, padding.top 149, padding.right 122, padding.bottom 82, margin.left 56, margin.right 54, margin.top 44, margin.bottom 22.

By operation (mismatch seeds): restyle 1173, add 877, none 535, move 438, remeasure 313, remove 194.

Largest mismatch clusters:

| Seeds | First seed | Cluster                     |
| ----: | ---------: | --------------------------- |
|   245 |         90 | `mismatch height add`       |
|   191 |          2 | `mismatch top add`          |
|   174 |        126 | `mismatch height none`      |
|   134 |        118 | `mismatch width add`        |
|   122 |         83 | `mismatch height move`      |
|   113 |         69 | `mismatch height remeasure` |
|   106 |        208 | `mismatch top none`         |
|   104 |          9 | `mismatch width none`       |
|   101 |          1 | `mismatch left add`         |
|    88 |         18 | `mismatch top move`         |

Non-finite clusters:

| Seeds | First seed | Cluster                                |
| ----: | ---------: | -------------------------------------- |
|    21 |        148 | `nonfinite live-only width add`        |
|     4 |       4549 | `nonfinite live-only width move`       |
|     2 |       1432 | `nonfinite both left add`              |
|     2 |       5872 | `nonfinite both left none`             |
|     1 |       8661 | `nonfinite both left move`             |
|     1 |       5243 | `nonfinite both left restyle:MinWidth` |
|     1 |       5723 | `nonfinite both left restyle:Padding`  |
|     1 |       4353 | `nonfinite both width add`             |

### nacar grid pass (this branch)

Mismatch clusters: 373 (3748 seeds). Non-finite clusters: 6 (26 seeds).

By field (mismatch seeds): height 1088, top 714, width 586, left 468, padding.left 251, padding.top 178, padding.right 155, padding.bottom 91, margin.left 67, margin.right 59, margin.top 58, margin.bottom 33.

By operation (mismatch seeds): restyle 1212, add 914, none 617, move 444, remeasure 352, remove 209.

Largest mismatch clusters:

| Seeds | First seed | Cluster                     |
| ----: | ---------: | --------------------------- |
|   256 |         90 | `mismatch height add`       |
|   213 |         75 | `mismatch height none`      |
|   175 |         66 | `mismatch top add`          |
|   141 |         45 | `mismatch width add`        |
|   116 |         64 | `mismatch height remeasure` |
|   115 |          5 | `mismatch width none`       |
|   109 |          1 | `mismatch left add`         |
|   106 |        173 | `mismatch height move`      |
|    98 |        208 | `mismatch top none`         |
|    93 |         18 | `mismatch top move`         |

Non-finite clusters:

| Seeds | First seed | Cluster                                    |
| ----: | ---------: | ------------------------------------------ |
|    17 |         45 | `nonfinite live-only width add`            |
|     4 |       1829 | `nonfinite live-only width move`           |
|     2 |       3005 | `nonfinite both left move`                 |
|     1 |       3092 | `nonfinite both left restyle:BoxSizing`    |
|     1 |       5723 | `nonfinite both left restyle:GridRowStart` |
|     1 |       1764 | `nonfinite both width restyle:JustifySelf` |

### v3.2.2 flex pass

Mismatch clusters: 339 (6512 seeds). Non-finite clusters: 51 (718 seeds).

By field (mismatch seeds): width 1702, height 1523, left 1199, top 967, padding.left 249, padding.top 166, margin.left 149, padding.right 148, margin.right 123, margin.top 103, padding.bottom 92, margin.bottom 91.

By operation (mismatch seeds): restyle 2013, none 1317, add 1268, move 807, remeasure 694, remove 413.

Largest mismatch clusters:

| Seeds | First seed | Cluster                    |
| ----: | ---------: | -------------------------- |
|   391 |          3 | `mismatch width none`      |
|   310 |         33 | `mismatch height none`     |
|   308 |        208 | `mismatch height add`      |
|   270 |         14 | `mismatch left none`       |
|   251 |        132 | `mismatch width add`       |
|   243 |         35 | `mismatch width move`      |
|   224 |         25 | `mismatch left add`        |
|   209 |         91 | `mismatch width remeasure` |
|   196 |        140 | `mismatch top add`         |
|   186 |        370 | `mismatch top none`        |

Non-finite clusters:

| Seeds | First seed | Cluster                                |
| ----: | ---------: | -------------------------------------- |
|   279 |          3 | `nonfinite both left add`              |
|   122 |         24 | `nonfinite both top add`               |
|    72 |         36 | `nonfinite both left move`             |
|    27 |        148 | `nonfinite live-only width add`        |
|    20 |         54 | `nonfinite both left remeasure`        |
|    19 |        926 | `nonfinite both left restyle:Display`  |
|    19 |          5 | `nonfinite both top move`              |
|    14 |        391 | `nonfinite both left none`             |
|    13 |       2142 | `nonfinite both height add`            |
|    12 |        560 | `nonfinite both left restyle:FlexWrap` |

## Determinism

- Same seed, same result: `--twice` over 10000 seeds reports 0 nondeterministic seeds for GCC Release flex, GCC Release grid and Clang Release flex. Clang Release grid was not run with `--twice`.
- Flex pass: the fingerprint `312a569fe05c2df0` is identical across GCC Release, Clang Release, GCC Debug and Clang ASan+UBSan (isolated). v3.2.2's flex fingerprint `20ec5d7093924328` is identical across GCC Release and Clang ASan+UBSan.
- Grid pass, before the draw-order fix: not identical across compilers. GCC (Debug and Release) gave `716e008103ea6300`; Clang (Debug, Release and ASan+UBSan) gave `b43b89e6a9782b80`. Mismatch and non-finite counts differed too (14913/3748 vs 14929/3744 mismatch steps/seeds). The grid tables in this file are from before the fix.
- Grid pass, after the fix (commit `a3039e06`): identical across GCC and Clang, Debug and Release, with fingerprint `b43b89e6a9782b80`. Its counts are the gate's baseline in `grid-baseline.txt`.

Where the grid difference comes from (what was checked):

- Bisection on prefix fingerprints puts the first diverging seed at **5**. `--trace-seed 5` (every compared field at every layout) shows the first differing field at step 3, node 0 (the root) width: `40` under GCC and `57.9047623` under Clang. Within each compiler, live and fresh agree on that field, so this is not a history effect. The two runs still disagree: the fingerprints differ, and so do the mismatch counts (14913 vs 14929 steps). The inputs differ too, which the root cause below explains.
- The oracle is the source, not Yoga (root cause below). A Clang-compiled oracle linked to GCC-compiled Yoga gives `b43b…`, and a GCC-compiled oracle linked to Clang-compiled Yoga gives `716e…`: the fingerprint follows the oracle's scenario generator, not the Yoga build. This corrects the earlier reading that the Yoga library decides.
- Not optimization level: Clang `-O0` equals Clang `-O3`, and GCC Debug equals GCC Release.
- Not uninitialized stack: Clang's Yoga built with `-ftrivial-auto-var-init=zero` and with `=pattern` keeps `b43b…`.
- Not uninitialized heap: `MALLOC_PERTURB_` set to 85, 170 and 255 leaves both fingerprints unchanged.
- Not caught by sanitizers on seed 5: the Clang build with ASan, UBSan and `float-cast-overflow`/`float-divide-by-zero` reports nothing.
- Yoga itself is not the source: with the oracle fixed as below, GCC and Clang Yoga give the same grid fingerprint in Debug and Release, and the flex fingerprint is unchanged.

Root cause: `gridTrack()` in `src/Properties.cpp` passes two `random.between()` draws as sibling arguments of `Value::ofTrack(4, …)`. The order of evaluation of function arguments is unspecified in C++ (`[expr.call]`). GCC evaluates them right to left and Clang left to right. Both orders consume the same two draws, so the random stream stays in step, but the minmax track's `minimum` and `number` get each other's value. On seed 5 the GCC scenario has `minmax(11, 3)` and the Clang scenario has `minmax(29, 2)`; both Yoga builds then lay out different inputs. A scratch program shows the order: `f(draw(), draw())` prints `minimum` first under GCC and `number` first under Clang, at `-O0` and `-O2`.

Fix: each draw goes into its own `const auto` local, in order, before the `return`. The fixed order is the one Clang uses, so the grid fingerprint is the Clang value, `b43b89e6a9782b80`, for GCC and Clang, Debug and Release. The flex fingerprint is `312a569fe05c2df0`. No other draw site has two draws in one expression: `resizeTracks(…, random.below(n), …, random)` draws once and passes the generator on, and the braced `LeafParams{.width = …, .height = …}` is sequenced by the standard.

A compiler-dependent scenario is still a determinism finding for the oracle: its output must not depend on the compiler.

## v3.2.2

The tag is much less history-independent: 6512 of 10000 seeds mismatch and 718 seeds produce non-finite values. Its grid pass does not exist. The oracle detects the API differences at compile time: no `YGJustifyAuto` (so `JustifyContent` and `AlignContent` default to `FlexStart`), and `YGNodeStyleGetGap` returns a float, so gap is not read back. The same oracle sources build against both trees; feature guards (`NACAR_ORACLE_HAS_*`) cover the v3.2.2 API gaps.

## Non-finite values

History-dependent NaN (`live-only`: live is NaN, fresh is finite): 25 seeds on this branch's flex pass, 21 on its grid pass, and 32 on v3.2.2. The rest are `both`: live and fresh are non-finite at the same field, so history does not change them. Why those inputs produce non-finite values is not checked here.

## Minimized reproductions

Every cluster has a minimized GoogleTest reproduction, generated by `nacar_oracle_run --clusters 1000`. Compiled alone against the same Yoga library, 1054 of 1064 repros fail as expected; the 10 that pass are listed in the section below.
This file inlines the ten largest mismatch clusters per tree, every non-finite cluster of the flex and grid passes (8 and 6), and the ten largest of v3.2.2's 51 non-finite clusters. The full set (one test per cluster, 1064 in total, about 77k lines) is not committed; regenerate it with the command above.

A note on the first cluster. Seed 90 (flex, `mismatch height add`, 245 seeds) reduces to a root with a max height of 37 and 15% padding on every edge, holding a measured leaf with a 100% flex basis. The root is laid out at width 319, an empty child is inserted at index 0, and the root is laid out again with an undefined width; the live height then differs from a fresh tree's. The shape resembles react/yoga#2019 (stale computed flex basis with percent flex-basis). Whether upstream has fixed #2019 on main is not checked here.

## Limitations and open items

- Grid readback: track counts and track values have no readback in the model check (`hasReadback` is false for them). Yoga reads an auto or span grid line as 0, so the readback cannot tell them apart; both are compared as auto.
- v3.2.2 gap is not read back, and its grid pass is not applicable.
- Grid cross-compiler divergence: root cause was the oracle's unsequenced draws in `gridTrack()` (see above), fixed in `src/Properties.cpp`.
- Clusters are keyed by output field and operation, which is what the runner can measure. They do not name a root cause; the repros do. Many clusters are small.
- Shrinking is greedy and per scenario. It stops at a local minimum, not necessarily the smallest scenario.

- Lint: clang-tidy with the upstream `.clang-tidy` (run with `-- -std=c++20`, since the compile database has no `-std`) still reports C-style variadic `snprintf` calls, pointer arithmetic and `reinterpret_cast` in the fork pipe I/O (Cli.cpp) and the byte decoder (Scenario.cpp), and a few false positives (ostringstream initialization, bool conversions inside gtest macros, member initialization of LiveTree/FreshTree). These are left as they are.

## Repros that do not reproduce standalone

Ten v3.2.2 non-finite repros pass when compiled alone: `v322-rel-flex-347` (height add, 13 seeds), `-350` (height move), `-354` (height restyle:MinHeight), `-357` (width add), `-370` (height none), `-377` (width move), `-380` (height remeasure), `-381` (height remove), `-382` (height restyle:FlexWrap), `-386` (width none). Their file names are in the generated repros directory, in the order of the cluster list.

What is known, all for the cluster `nonfinite both height add` (first seed 2142):

- The engine's NaN is real: `--detail-seed 2142` on v3.2.2 shows it at step 25 in node 2 height, in both trees. Isolated minimization of seed 2142 (`--seeds 1 --first 2142 --clusters 50`) gives the same minimal body as the saved repro, apart from the seed count and test name.
- It is not heap content: the NaN is unchanged with `MALLOC_PERTURB_` unset, 0, 85, 170 and 255.
- It is not optimization: the repro passes at -O0, -O1, -O2 and -O3.
- It is not a missed intermediate state: every node is finite after each layout call in the repro.
- It is not the enum mapping: the printed name and the applied value come from the same table.
- Every one of the ten contains `YGNodeStyleSetJustifyContent`. Ten of the 51 v3.2.2 non-finite repros have one, and none of the other 41 does. None of the flex or grid non-finite repros has one.
- Replacing `YGJustifySpaceAround` with `YGJustifySpaceBetween` in the repro makes it fail: root and node 1 heights are NaN in both trees. So v3.2.2 does produce non-finite values for this shape, and the printed `SpaceAround` is not the engine's trigger.

The minimizer reproduces these clusters in the engine, but the printed test does not. The cause is not located: the printer or the minimizer differs from the engine for these JustifyContent cases. Until it is fixed, these ten clusters have no working standalone repro. The counts come from the engine, not the printed repros, so the gap does not change them.

## Fuzzing

The libFuzzer target `nacar_oracle_fuzz` (Clang, ASan+UBSan build) ran with an empty corpus for up to 120 s. It stopped at its first abort, after about 12k executions in about 2 s. Replaying the crashing input with the same build gives `mismatch_steps 1`, `asserted 0`, `nonfinite_steps 0`, and no sanitizer diagnostics. The harness aborts on any mismatch, assert or non-finite result, so the fuzzer exercises that abort path; it adds no new class. The corpus and the crash artifact are not committed.

## Reproduce

```sh
build/gcc-release/nacar/oracle/nacar_oracle_run --seeds 10000 --clusters 20
build/gcc-release/nacar/oracle/nacar_oracle_run --grid --seeds 10000 --clusters 20
build/gcc-release/nacar/oracle/nacar_oracle_run --grid --trace-seed 5 > trace.txt
build/gcc-release/nacar/oracle/nacar_oracle_run --repro-seed 90
```

## Inlined reproductions

### nacar flex pass (this branch)

<details><summary>cluster mismatch height add (245 seeds), minimal steps 2</summary>

```cpp
// cluster mismatch height add (245 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster0) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetMaxHeight(n0, 37.0F);
  YGNodeStyleSetPaddingPercent(n0, YGEdgeAll, 15.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 14.0F, .height = 22.0F};
  YGNodeStyleSetFlexBasisPercent(n1, 100.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, 319.0F, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetMaxHeight(f0, 37.0F);
  YGNodeStyleSetPaddingPercent(f0, YGEdgeAll, 15.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetFlexBasisPercent(f1, 100.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster mismatch top add (191 seeds), minimal steps 2</summary>

```cpp
// cluster mismatch top add (191 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster1) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetHeight(n0, 73.0F);
  YGNodeStyleSetPaddingPercent(n0, YGEdgeTop, 33.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasisPercent(n1, 97.0F);
  YGNodeStyleSetMarginAuto(n1, YGEdgeTop);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, 92.0F, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetHeight(f0, 73.0F);
  YGNodeStyleSetPaddingPercent(f0, YGEdgeTop, 33.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexBasisPercent(f1, 97.0F);
  YGNodeStyleSetMarginAuto(f1, YGEdgeTop);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, 92.0F, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster mismatch height none (174 seeds), minimal steps 2</summary>

```cpp
// cluster mismatch height none (174 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster2) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasis(n1, 59.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, YGUndefined, 142.0F, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexBasis(f1, 59.0F);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, YGUndefined, 142.0F, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>

<details><summary>cluster mismatch width add (134 seeds), minimal steps 2</summary>

```cpp
// cluster mismatch width add (134 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster3) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 66.0F, .height = 9.0F};
  YGNodeStyleSetFlexBasis(n1, 20.0F);
  YGNodeStyleSetAspectRatio(n1, 1.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, 40.0F, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetFlexBasis(f1, 20.0F);
  YGNodeStyleSetAspectRatio(f1, 1.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, YGUndefined, 40.0F, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster mismatch height move (122 seeds), minimal steps 3</summary>

```cpp
// cluster mismatch height move (122 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster4) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasis(n1, 12.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(n0, n2);
  YGNodeInsertChild(n0, n2, 1);
  YGNodeCalculateLayout(n0, YGUndefined, 107.0F, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexBasis(f1, 12.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeInsertChild(f0, f2, 1);
  YGNodeCalculateLayout(f0, YGUndefined, 107.0F, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster mismatch height remeasure (113 seeds), minimal steps 3</summary>

```cpp
// cluster mismatch height remeasure (113 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster5) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(n0, YGFlexDirectionRowReverse);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasis(n1, 79.0F);
  YGNodeStyleSetAspectRatio(n1, 2.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, 445.0F, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRowReverse);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexBasis(f1, 79.0F);
  YGNodeStyleSetAspectRatio(f1, 2.0F);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, 445.0F, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>

<details><summary>cluster mismatch top none (106 seeds), minimal steps 3</summary>

```cpp
// cluster mismatch top none (106 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster6) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf2{};
  YGNodeSetMeasureFunc(n2, nacar::oracle::measureLeaf);
  YGNodeSetContext(n2, &leaf2);
  leaf2 = nacar::oracle::LeafParams{.width = 87.0F, .height = 8.0F};
  YGNodeStyleSetFlexBasis(n2, 57.0F);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, YGUndefined, 257.0F, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f2, nacar::oracle::measureLeaf);
  YGNodeSetContext(f2, &leaf2);
  YGNodeStyleSetFlexBasis(f2, 57.0F);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, YGUndefined, 257.0F, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster mismatch width none (104 seeds), minimal steps 8</summary>

```cpp
// cluster mismatch width none (104 seeds), minimal steps 8
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster7) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetPaddingPercent(n0, YGEdgeStart, 60.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf2{};
  YGNodeSetMeasureFunc(n2, nacar::oracle::measureLeaf);
  YGNodeSetContext(n2, &leaf2);
  leaf2 = nacar::oracle::LeafParams{.width = 54.0F, .height = 23.0F};
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n3 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidthPercent(n3, 73.0F);
  YGNodeInsertChild(n0, n3, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n4 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(n4, 9.0F);
  YGNodeInsertChild(n0, n4, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(n0, n1);
  YGNodeFreeRecursive(n1);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(n0, n2);
  YGNodeFreeRecursive(n2);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(n0, n3);
  YGNodeInsertChild(n4, n3, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, 473.0F, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetPaddingPercent(f0, YGEdgeStart, 60.0F);
  YGNodeRef f3 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetWidthPercent(f3, 73.0F);
  YGNodeRef f4 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetWidth(f4, 9.0F);
  YGNodeInsertChild(f0, f4, 0);
  YGNodeInsertChild(f4, f3, 0);
  YGNodeCalculateLayout(f0, 473.0F, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n3, f3, "node 3");
  nacar::oracle::expectFiniteLayout(n3, "live node 3");
  nacar::oracle::expectFiniteLayout(f3, "fresh node 3");
  nacar::oracle::expectSameLayout(n4, f4, "node 4");
  nacar::oracle::expectFiniteLayout(n4, "live node 4");
  nacar::oracle::expectFiniteLayout(f4, "fresh node 4");
}
```

</details>

<details><summary>cluster mismatch left add (101 seeds), minimal steps 2</summary>

```cpp
// cluster mismatch left add (101 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster8) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(n0, YGFlexDirectionRowReverse);
  YGNodeStyleSetHeight(n0, 79.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 88.0F, .height = 24.0F};
  YGNodeStyleSetFlexBasis(n1, 42.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, 50.0F, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRowReverse);
  YGNodeStyleSetHeight(f0, 79.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetFlexBasis(f1, 42.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, 50.0F, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster mismatch top move (88 seeds), minimal steps 3</summary>

```cpp
// cluster mismatch top move (88 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster9) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasis(n2, 18.0F);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(n0, n1);
  YGNodeInsertChild(n0, n1, 1);
  YGNodeCalculateLayout(n0, YGUndefined, 453.0F, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexBasis(f2, 18.0F);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, YGUndefined, 453.0F, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster nonfinite live-only width add (21 seeds), minimal steps 6</summary>

```cpp
// cluster nonfinite live-only width add (21 seeds), minimal steps 6
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster0) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n3 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n3, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n4 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(n4, YGDisplayNone);
  YGNodeInsertChild(n0, n4, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(n0, n3);
  YGNodeInsertChild(n4, n3, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n5 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n3, n5, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f3 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f4 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDisplay(f4, YGDisplayNone);
  YGNodeRef f5 = YGNodeNewWithConfig(freshConfig);
  YGNodeInsertChild(f0, f4, 0);
  YGNodeInsertChild(f0, f2, 1);
  YGNodeInsertChild(f0, f1, 2);
  YGNodeInsertChild(f3, f5, 0);
  YGNodeInsertChild(f4, f3, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
  nacar::oracle::expectSameLayout(n3, f3, "node 3");
  nacar::oracle::expectFiniteLayout(n3, "live node 3");
  nacar::oracle::expectFiniteLayout(f3, "fresh node 3");
  nacar::oracle::expectSameLayout(n4, f4, "node 4");
  nacar::oracle::expectFiniteLayout(n4, "live node 4");
  nacar::oracle::expectFiniteLayout(f4, "fresh node 4");
  nacar::oracle::expectSameLayout(n5, f5, "node 5");
  nacar::oracle::expectFiniteLayout(n5, "live node 5");
  nacar::oracle::expectFiniteLayout(f5, "fresh node 5");
}
```

</details>

<details><summary>cluster nonfinite live-only width move (4 seeds), minimal steps 7</summary>

```cpp
// cluster nonfinite live-only width move (4 seeds), minimal steps 7
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster1) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf2{};
  YGNodeSetMeasureFunc(n2, nacar::oracle::measureLeaf);
  YGNodeSetContext(n2, &leaf2);
  leaf2 = nacar::oracle::LeafParams{.width = 34.0F, .height = 24.0F};
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n3 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf3{};
  YGNodeSetMeasureFunc(n3, nacar::oracle::measureLeaf);
  YGNodeSetContext(n3, &leaf3);
  leaf3 = nacar::oracle::LeafParams{.width = 91.0F, .height = 22.0F};
  YGNodeInsertChild(n0, n3, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n4 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf4{};
  YGNodeSetMeasureFunc(n4, nacar::oracle::measureLeaf);
  YGNodeSetContext(n4, &leaf4);
  leaf4 = nacar::oracle::LeafParams{.width = 37.0F, .height = 15.0F};
  YGNodeInsertChild(n0, n4, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n5 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(n5, YGDisplayNone);
  YGNodeInsertChild(n1, n5, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n6 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n5, n6, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(n0, n2);
  YGNodeInsertChild(n6, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f2, nacar::oracle::measureLeaf);
  YGNodeSetContext(f2, &leaf2);
  YGNodeRef f3 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f3, nacar::oracle::measureLeaf);
  YGNodeSetContext(f3, &leaf3);
  YGNodeRef f4 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f4, nacar::oracle::measureLeaf);
  YGNodeSetContext(f4, &leaf4);
  YGNodeRef f5 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDisplay(f5, YGDisplayNone);
  YGNodeRef f6 = YGNodeNewWithConfig(freshConfig);
  YGNodeInsertChild(f0, f4, 0);
  YGNodeInsertChild(f0, f3, 1);
  YGNodeInsertChild(f0, f1, 2);
  YGNodeInsertChild(f1, f5, 0);
  YGNodeInsertChild(f5, f6, 0);
  YGNodeInsertChild(f6, f2, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
  nacar::oracle::expectSameLayout(n3, f3, "node 3");
  nacar::oracle::expectFiniteLayout(n3, "live node 3");
  nacar::oracle::expectFiniteLayout(f3, "fresh node 3");
  nacar::oracle::expectSameLayout(n4, f4, "node 4");
  nacar::oracle::expectFiniteLayout(n4, "live node 4");
  nacar::oracle::expectFiniteLayout(f4, "fresh node 4");
  nacar::oracle::expectSameLayout(n5, f5, "node 5");
  nacar::oracle::expectFiniteLayout(n5, "live node 5");
  nacar::oracle::expectFiniteLayout(f5, "fresh node 5");
  nacar::oracle::expectSameLayout(n6, f6, "node 6");
  nacar::oracle::expectFiniteLayout(n6, "live node 6");
  nacar::oracle::expectFiniteLayout(f6, "fresh node 6");
}
```

</details>

<details><summary>cluster nonfinite both left add (2 seeds), minimal steps 3</summary>

```cpp
// cluster nonfinite both left add (2 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster2) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDirection(n0, YGDirectionLTR);
  YGNodeStyleSetFlexWrap(n0, YGWrapWrapReverse);
  YGNodeStyleSetMaxWidth(n0, 81.0F);
  YGNodeStyleSetFlexDirection(n0, YGFlexDirectionRow);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 44.0F, .height = 11.0F};
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf2{};
  YGNodeSetMeasureFunc(n2, nacar::oracle::measureLeaf);
  YGNodeSetContext(n2, &leaf2);
  leaf2 = nacar::oracle::LeafParams{.width = 63.0F, .height = 20.0F};
  YGNodeStyleSetMarginAuto(n2, YGEdgeLeft);
  YGNodeStyleSetMargin(n2, YGEdgeEnd, 6.0F);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDirection(f0, YGDirectionLTR);
  YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRow);
  YGNodeStyleSetFlexWrap(f0, YGWrapWrapReverse);
  YGNodeStyleSetMaxWidth(f0, 81.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f2, nacar::oracle::measureLeaf);
  YGNodeSetContext(f2, &leaf2);
  YGNodeStyleSetMarginAuto(f2, YGEdgeLeft);
  YGNodeStyleSetMargin(f2, YGEdgeEnd, 6.0F);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionRTL);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster nonfinite both left none (2 seeds), minimal steps 4</summary>

```cpp
// cluster nonfinite both left none (2 seeds), minimal steps 4
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster3) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(n0, YGFlexDirectionRowReverse);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetMarginAuto(n1, YGEdgeRight);
  YGNodeStyleSetMargin(n1, YGEdgeEnd, 3.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetDirection(n0, YGDirectionRTL);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n2, 1);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, 197.0F, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDirection(f0, YGDirectionRTL);
  YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRowReverse);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetMarginAuto(f1, YGEdgeRight);
  YGNodeStyleSetMargin(f1, YGEdgeEnd, 3.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeInsertChild(f0, f2, 1);
  YGNodeCalculateLayout(f0, 197.0F, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster nonfinite both left move (1 seeds), minimal steps 3</summary>

```cpp
// cluster nonfinite both left move (1 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster4) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDirection(n1, YGDirectionRTL);
  YGNodeStyleSetFlexDirection(n1, YGFlexDirectionRow);
  YGNodeStyleSetMargin(n1, YGEdgeRight, 4.0F);
  YGNodeStyleSetMargin(n1, YGEdgeStart, 2.0F);
  YGNodeStyleSetMarginPercent(n1, YGEdgeAll, 98.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf2{};
  YGNodeSetMeasureFunc(n2, nacar::oracle::measureLeaf);
  YGNodeSetContext(n2, &leaf2);
  leaf2 = nacar::oracle::LeafParams{.width = 24.0F, .height = 18.0F};
  YGNodeStyleSetMarginAuto(n2, YGEdgeRight);
  YGNodeStyleSetMargin(n2, YGEdgeEnd, 3.0F);
  YGNodeInsertChild(n1, n2, 0);
  YGNodeCalculateLayout(n0, 246.0F, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(n0, n1);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDirection(f1, YGDirectionRTL);
  YGNodeStyleSetFlexDirection(f1, YGFlexDirectionRow);
  YGNodeStyleSetMargin(f1, YGEdgeRight, 4.0F);
  YGNodeStyleSetMargin(f1, YGEdgeStart, 2.0F);
  YGNodeStyleSetMarginPercent(f1, YGEdgeAll, 98.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f2, nacar::oracle::measureLeaf);
  YGNodeSetContext(f2, &leaf2);
  YGNodeStyleSetMarginAuto(f2, YGEdgeRight);
  YGNodeStyleSetMargin(f2, YGEdgeEnd, 3.0F);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeInsertChild(f1, f2, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster nonfinite both left restyle:MinWidth (1 seeds), minimal steps 2</summary>

```cpp
// cluster nonfinite both left restyle:MinWidth (1 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster5) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDirection(n0, YGDirectionRTL);
  YGNodeStyleSetFlexDirection(n0, YGFlexDirectionRow);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 42.0F, .height = 19.0F};
  YGNodeStyleSetMargin(n1, YGEdgeLeft, 5.0F);
  YGNodeStyleSetMargin(n1, YGEdgeEnd, 4.0F);
  YGNodeStyleSetMarginAuto(n1, YGEdgeHorizontal);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, 463.0F, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDirection(f0, YGDirectionRTL);
  YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRow);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetMargin(f1, YGEdgeLeft, 5.0F);
  YGNodeStyleSetMargin(f1, YGEdgeEnd, 4.0F);
  YGNodeStyleSetMarginAuto(f1, YGEdgeHorizontal);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, 463.0F, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>

<details><summary>cluster nonfinite both left restyle:Padding (1 seeds), minimal steps 3</summary>

```cpp
// cluster nonfinite both left restyle:Padding (1 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster6) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDirection(n0, YGDirectionRTL);
  YGNodeStyleSetFlexDirection(n0, YGFlexDirectionRow);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 66.0F, .height = 21.0F};
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetMarginAuto(n2, YGEdgeRight);
  YGNodeStyleSetMargin(n2, YGEdgeEnd, 7.0F);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, 186.0F, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDirection(f0, YGDirectionRTL);
  YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRow);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetMarginAuto(f2, YGEdgeRight);
  YGNodeStyleSetMargin(f2, YGEdgeEnd, 7.0F);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, 186.0F, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster nonfinite both width add (1 seeds), minimal steps 2</summary>

```cpp
// cluster nonfinite both width add (1 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster7) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDirection(n0, YGDirectionLTR);
  YGNodeStyleSetFlexDirection(n0, YGFlexDirectionRowReverse);
  YGNodeStyleSetMinWidth(n0, 36.0F);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetMargin(n1, YGEdgeRight, 6.0F);
  YGNodeStyleSetMargin(n1, YGEdgeEnd, 8.0F);
  YGNodeStyleSetMarginAuto(n1, YGEdgeHorizontal);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDirection(f0, YGDirectionLTR);
  YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRowReverse);
  YGNodeStyleSetMinWidth(f0, 36.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetMargin(f1, YGEdgeRight, 6.0F);
  YGNodeStyleSetMargin(f1, YGEdgeEnd, 8.0F);
  YGNodeStyleSetMarginAuto(f1, YGEdgeHorizontal);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionRTL);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>

### nacar grid pass (this branch)

<details><summary>cluster mismatch height add (256 seeds), minimal steps 2</summary>

```cpp
// cluster mismatch height add (256 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster0) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetMaxHeight(n0, 37.0F);
  YGNodeStyleSetPaddingPercent(n0, YGEdgeAll, 15.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 1);
  YGNodeStyleSetGridTemplateColumn(n0, 0, YGGridTrackTypePoints, 52.0F);
  YGNodeStyleSetGridTemplateRowsCount(n0, 0);
  YGNodeStyleSetGridAutoColumnsCount(n0, 2);
  YGNodeStyleSetGridAutoColumn(n0, 0, YGGridTrackTypePercent, 58.0F);
  YGNodeStyleSetGridAutoColumn(n0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRowsCount(n0, 0);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 14.0F, .height = 22.0F};
  YGNodeStyleSetFlexBasisPercent(n1, 100.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n1, 2);
  YGNodeStyleSetGridTemplateColumn(n1, 0, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateColumn(n1, 1, YGGridTrackTypePercent, 53.0F);
  YGNodeStyleSetGridTemplateRowsCount(n1, 1);
  YGNodeStyleSetGridTemplateRow(n1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoColumnsCount(n1, 0);
  YGNodeStyleSetGridAutoRowsCount(n1, 2);
  YGNodeStyleSetGridAutoRowMinMax(n1, 0, YGGridTrackTypePoints, 36.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridAutoRowMinMax(n1, 1, YGGridTrackTypePoints, 9.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, 319.0F, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n2, 0);
  YGNodeStyleSetGridTemplateRowsCount(n2, 0);
  YGNodeStyleSetGridAutoColumnsCount(n2, 2);
  YGNodeStyleSetGridAutoColumn(n2, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n2, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n2, 1);
  YGNodeStyleSetGridAutoRowMinMax(n2, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetMaxHeight(f0, 37.0F);
  YGNodeStyleSetPaddingPercent(f0, YGEdgeAll, 15.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f0, 1);
  YGNodeStyleSetGridTemplateRowsCount(f0, 0);
  YGNodeStyleSetGridAutoColumnsCount(f0, 2);
  YGNodeStyleSetGridAutoRowsCount(f0, 0);
  YGNodeStyleSetGridTemplateColumn(f0, 0, YGGridTrackTypePoints, 52.0F);
  YGNodeStyleSetGridAutoColumn(f0, 0, YGGridTrackTypePercent, 58.0F);
  YGNodeStyleSetGridAutoColumn(f0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetFlexBasisPercent(f1, 100.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f1, 2);
  YGNodeStyleSetGridTemplateRowsCount(f1, 1);
  YGNodeStyleSetGridAutoColumnsCount(f1, 0);
  YGNodeStyleSetGridAutoRowsCount(f1, 2);
  YGNodeStyleSetGridTemplateColumn(f1, 0, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateColumn(f1, 1, YGGridTrackTypePercent, 53.0F);
  YGNodeStyleSetGridTemplateRow(f1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRowMinMax(f1, 0, YGGridTrackTypePoints, 36.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridAutoRowMinMax(f1, 1, YGGridTrackTypePoints, 9.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f2, 0);
  YGNodeStyleSetGridTemplateRowsCount(f2, 0);
  YGNodeStyleSetGridAutoColumnsCount(f2, 2);
  YGNodeStyleSetGridAutoRowsCount(f2, 1);
  YGNodeStyleSetGridAutoColumn(f2, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(f2, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowMinMax(f2, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster mismatch height none (213 seeds), minimal steps 2</summary>

```cpp
// cluster mismatch height none (213 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster1) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 0);
  YGNodeStyleSetGridTemplateRowsCount(n0, 2);
  YGNodeStyleSetGridTemplateRow(n0, 0, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridTemplateRow(n0, 1, YGGridTrackTypePercent, 93.0F);
  YGNodeStyleSetGridAutoColumnsCount(n0, 0);
  YGNodeStyleSetGridAutoRowsCount(n0, 1);
  YGNodeStyleSetGridAutoRow(n0, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 61.0F, .height = 6.0F};
  YGNodeStyleSetFlexBasis(n1, 26.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n1, 1);
  YGNodeStyleSetGridTemplateColumn(n1, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateRowsCount(n1, 0);
  YGNodeStyleSetGridAutoColumnsCount(n1, 1);
  YGNodeStyleSetGridAutoColumn(n1, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoRowsCount(n1, 1);
  YGNodeStyleSetGridAutoRow(n1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, YGUndefined, 318.0F, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f0, 0);
  YGNodeStyleSetGridTemplateRowsCount(f0, 2);
  YGNodeStyleSetGridAutoColumnsCount(f0, 0);
  YGNodeStyleSetGridAutoRowsCount(f0, 1);
  YGNodeStyleSetGridTemplateRow(f0, 0, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridTemplateRow(f0, 1, YGGridTrackTypePercent, 93.0F);
  YGNodeStyleSetGridAutoRow(f0, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetFlexBasis(f1, 26.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f1, 1);
  YGNodeStyleSetGridTemplateRowsCount(f1, 0);
  YGNodeStyleSetGridAutoColumnsCount(f1, 1);
  YGNodeStyleSetGridAutoRowsCount(f1, 1);
  YGNodeStyleSetGridTemplateColumn(f1, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoColumn(f1, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoRow(f1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, YGUndefined, 318.0F, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>

<details><summary>cluster mismatch top add (175 seeds), minimal steps 2</summary>

```cpp
// cluster mismatch top add (175 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster2) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 2);
  YGNodeStyleSetGridTemplateColumn(n0, 0, YGGridTrackTypePercent, 93.0F);
  YGNodeStyleSetGridTemplateColumnMinMax(n0, 1, YGGridTrackTypePoints, 11.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridTemplateRowsCount(n0, 0);
  YGNodeStyleSetGridAutoColumnsCount(n0, 2);
  YGNodeStyleSetGridAutoColumn(n0, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoColumn(n0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRowsCount(n0, 2);
  YGNodeStyleSetGridAutoRow(n0, 0, YGGridTrackTypePoints, 90.0F);
  YGNodeStyleSetGridAutoRowMinMax(n0, 1, YGGridTrackTypePoints, 32.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 80.0F, .height = 3.0F};
  YGNodeStyleSetFlexBasis(n1, 72.0F);
  YGNodeStyleSetMarginAuto(n1, YGEdgeAll);
  YGNodeStyleSetGridTemplateColumnsCount(n1, 0);
  YGNodeStyleSetGridTemplateRowsCount(n1, 2);
  YGNodeStyleSetGridTemplateRow(n1, 0, YGGridTrackTypePercent, 48.0F);
  YGNodeStyleSetGridTemplateRowMinMax(n1, 1, YGGridTrackTypePoints, 25.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoColumnsCount(n1, 0);
  YGNodeStyleSetGridAutoRowsCount(n1, 2);
  YGNodeStyleSetGridAutoRowMinMax(n1, 0, YGGridTrackTypePoints, 45.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoRow(n1, 1, YGGridTrackTypePoints, 94.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n2, 0);
  YGNodeStyleSetGridTemplateRowsCount(n2, 0);
  YGNodeStyleSetGridAutoColumnsCount(n2, 2);
  YGNodeStyleSetGridAutoColumn(n2, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n2, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n2, 1);
  YGNodeStyleSetGridAutoRowMinMax(n2, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, 78.0F, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f0, 2);
  YGNodeStyleSetGridTemplateRowsCount(f0, 0);
  YGNodeStyleSetGridAutoColumnsCount(f0, 2);
  YGNodeStyleSetGridAutoRowsCount(f0, 2);
  YGNodeStyleSetGridTemplateColumn(f0, 0, YGGridTrackTypePercent, 93.0F);
  YGNodeStyleSetGridTemplateColumnMinMax(f0, 1, YGGridTrackTypePoints, 11.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridAutoColumn(f0, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoColumn(f0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRow(f0, 0, YGGridTrackTypePoints, 90.0F);
  YGNodeStyleSetGridAutoRowMinMax(f0, 1, YGGridTrackTypePoints, 32.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetFlexBasis(f1, 72.0F);
  YGNodeStyleSetMarginAuto(f1, YGEdgeAll);
  YGNodeStyleSetGridTemplateColumnsCount(f1, 0);
  YGNodeStyleSetGridTemplateRowsCount(f1, 2);
  YGNodeStyleSetGridAutoColumnsCount(f1, 0);
  YGNodeStyleSetGridAutoRowsCount(f1, 2);
  YGNodeStyleSetGridTemplateRow(f1, 0, YGGridTrackTypePercent, 48.0F);
  YGNodeStyleSetGridTemplateRowMinMax(f1, 1, YGGridTrackTypePoints, 25.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoRowMinMax(f1, 0, YGGridTrackTypePoints, 45.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoRow(f1, 1, YGGridTrackTypePoints, 94.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f2, 0);
  YGNodeStyleSetGridTemplateRowsCount(f2, 0);
  YGNodeStyleSetGridAutoColumnsCount(f2, 2);
  YGNodeStyleSetGridAutoRowsCount(f2, 1);
  YGNodeStyleSetGridAutoColumn(f2, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(f2, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowMinMax(f2, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, YGUndefined, 78.0F, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster mismatch width add (141 seeds), minimal steps 3</summary>

```cpp
// cluster mismatch width add (141 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster3) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 0);
  YGNodeStyleSetGridTemplateRowsCount(n0, 0);
  YGNodeStyleSetGridAutoColumnsCount(n0, 2);
  YGNodeStyleSetGridAutoColumn(n0, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n0, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n0, 1);
  YGNodeStyleSetGridAutoRowMinMax(n0, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(n1, YGDisplayNone);
  YGNodeStyleSetGridTemplateColumnsCount(n1, 2);
  YGNodeStyleSetGridTemplateColumn(n1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateColumn(n1, 1, YGGridTrackTypePercent, 51.0F);
  YGNodeStyleSetGridTemplateRowsCount(n1, 0);
  YGNodeStyleSetGridAutoColumnsCount(n1, 2);
  YGNodeStyleSetGridAutoColumn(n1, 0, YGGridTrackTypePercent, 13.0F);
  YGNodeStyleSetGridAutoColumn(n1, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRowsCount(n1, 0);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n2, 0);
  YGNodeStyleSetGridTemplateRowsCount(n2, 0);
  YGNodeStyleSetGridAutoColumnsCount(n2, 2);
  YGNodeStyleSetGridAutoColumn(n2, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n2, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n2, 1);
  YGNodeStyleSetGridAutoRowMinMax(n2, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(n1, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);
  YGNodeRef n3 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n3, 0);
  YGNodeStyleSetGridTemplateRowsCount(n3, 0);
  YGNodeStyleSetGridAutoColumnsCount(n3, 2);
  YGNodeStyleSetGridAutoColumn(n3, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n3, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n3, 1);
  YGNodeStyleSetGridAutoRowMinMax(n3, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(n2, n3, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f0, 0);
  YGNodeStyleSetGridTemplateRowsCount(f0, 0);
  YGNodeStyleSetGridAutoColumnsCount(f0, 2);
  YGNodeStyleSetGridAutoRowsCount(f0, 1);
  YGNodeStyleSetGridAutoColumn(f0, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(f0, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowMinMax(f0, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDisplay(f1, YGDisplayNone);
  YGNodeStyleSetGridTemplateColumnsCount(f1, 2);
  YGNodeStyleSetGridTemplateRowsCount(f1, 0);
  YGNodeStyleSetGridAutoColumnsCount(f1, 2);
  YGNodeStyleSetGridAutoRowsCount(f1, 0);
  YGNodeStyleSetGridTemplateColumn(f1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateColumn(f1, 1, YGGridTrackTypePercent, 51.0F);
  YGNodeStyleSetGridAutoColumn(f1, 0, YGGridTrackTypePercent, 13.0F);
  YGNodeStyleSetGridAutoColumn(f1, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f2, 0);
  YGNodeStyleSetGridTemplateRowsCount(f2, 0);
  YGNodeStyleSetGridAutoColumnsCount(f2, 2);
  YGNodeStyleSetGridAutoRowsCount(f2, 1);
  YGNodeStyleSetGridAutoColumn(f2, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(f2, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowMinMax(f2, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeRef f3 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f3, 0);
  YGNodeStyleSetGridTemplateRowsCount(f3, 0);
  YGNodeStyleSetGridAutoColumnsCount(f3, 2);
  YGNodeStyleSetGridAutoRowsCount(f3, 1);
  YGNodeStyleSetGridAutoColumn(f3, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(f3, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowMinMax(f3, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeInsertChild(f1, f2, 0);
  YGNodeInsertChild(f2, f3, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionRTL);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
  nacar::oracle::expectSameLayout(n3, f3, "node 3");
  nacar::oracle::expectFiniteLayout(n3, "live node 3");
  nacar::oracle::expectFiniteLayout(f3, "fresh node 3");
}
```

</details>

<details><summary>cluster mismatch height remeasure (116 seeds), minimal steps 3</summary>

```cpp
// cluster mismatch height remeasure (116 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster4) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetWidth(n0, 20.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 0);
  YGNodeStyleSetGridTemplateRowsCount(n0, 0);
  YGNodeStyleSetGridAutoColumnsCount(n0, 2);
  YGNodeStyleSetGridAutoColumn(n0, 0, YGGridTrackTypePoints, 64.0F);
  YGNodeStyleSetGridAutoColumn(n0, 1, YGGridTrackTypePercent, 72.0F);
  YGNodeStyleSetGridAutoRowsCount(n0, 0);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetBoxSizing(n1, YGBoxSizingContentBox);
  YGNodeStyleSetPaddingPercent(n1, YGEdgeAll, 5.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n1, 0);
  YGNodeStyleSetGridTemplateRowsCount(n1, 2);
  YGNodeStyleSetGridTemplateRowMinMax(n1, 0, YGGridTrackTypePoints, 3.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridTemplateRow(n1, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoColumnsCount(n1, 2);
  YGNodeStyleSetGridAutoColumn(n1, 0, YGGridTrackTypePoints, 19.0F);
  YGNodeStyleSetGridAutoColumn(n1, 1, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridAutoRowsCount(n1, 2);
  YGNodeStyleSetGridAutoRow(n1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRow(n1, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetMinHeight(n1, 46.0F);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);
  YGNodeCalculateLayout(n0, 448.0F, YGUndefined, YGDirectionRTL);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetWidth(f0, 20.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f0, 0);
  YGNodeStyleSetGridTemplateRowsCount(f0, 0);
  YGNodeStyleSetGridAutoColumnsCount(f0, 2);
  YGNodeStyleSetGridAutoRowsCount(f0, 0);
  YGNodeStyleSetGridAutoColumn(f0, 0, YGGridTrackTypePoints, 64.0F);
  YGNodeStyleSetGridAutoColumn(f0, 1, YGGridTrackTypePercent, 72.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetBoxSizing(f1, YGBoxSizingContentBox);
  YGNodeStyleSetMinHeight(f1, 46.0F);
  YGNodeStyleSetPaddingPercent(f1, YGEdgeAll, 5.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f1, 0);
  YGNodeStyleSetGridTemplateRowsCount(f1, 2);
  YGNodeStyleSetGridAutoColumnsCount(f1, 2);
  YGNodeStyleSetGridAutoRowsCount(f1, 2);
  YGNodeStyleSetGridTemplateRowMinMax(f1, 0, YGGridTrackTypePoints, 3.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridTemplateRow(f1, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoColumn(f1, 0, YGGridTrackTypePoints, 19.0F);
  YGNodeStyleSetGridAutoColumn(f1, 1, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridAutoRow(f1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRow(f1, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, 448.0F, YGUndefined, YGDirectionRTL);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>

<details><summary>cluster mismatch width none (115 seeds), minimal steps 5</summary>

```cpp
// cluster mismatch width none (115 seeds), minimal steps 5
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster5) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 2.625F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(n0, YGDisplayGrid);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 2);
  YGNodeStyleSetGridTemplateColumn(n0, 0, YGGridTrackTypePoints, 20.0F);
  YGNodeStyleSetGridTemplateColumnMinMax(n0, 1, YGGridTrackTypePoints, 11.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateRowsCount(n0, 0);
  YGNodeStyleSetGridAutoColumnsCount(n0, 0);
  YGNodeStyleSetGridAutoRowsCount(n0, 2);
  YGNodeStyleSetGridAutoRowMinMax(n0, 0, YGGridTrackTypePoints, 11.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridAutoRow(n0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 74.0F, .height = 16.0F};
  YGNodeStyleSetGridTemplateColumnsCount(n1, 2);
  YGNodeStyleSetGridTemplateColumn(n1, 0, YGGridTrackTypePoints, 89.0F);
  YGNodeStyleSetGridTemplateColumn(n1, 1, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateRowsCount(n1, 0);
  YGNodeStyleSetGridAutoColumnsCount(n1, 0);
  YGNodeStyleSetGridAutoRowsCount(n1, 1);
  YGNodeStyleSetGridAutoRow(n1, 0, YGGridTrackTypePoints, 32.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetMargin(n2, YGEdgeEnd, 4.0F);
  YGNodeStyleSetGridColumnEnd(n2, 4);
  YGNodeStyleSetGridTemplateColumnsCount(n2, 2);
  YGNodeStyleSetGridTemplateColumn(n2, 0, YGGridTrackTypePercent, 54.0F);
  YGNodeStyleSetGridTemplateColumnMinMax(n2, 1, YGGridTrackTypePoints, 22.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridTemplateRowsCount(n2, 2);
  YGNodeStyleSetGridTemplateRow(n2, 0, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateRow(n2, 1, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridAutoColumnsCount(n2, 1);
  YGNodeStyleSetGridAutoColumn(n2, 0, YGGridTrackTypePoints, 2.0F);
  YGNodeStyleSetGridAutoRowsCount(n2, 2);
  YGNodeStyleSetGridAutoRow(n2, 0, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridAutoRowMinMax(n2, 1, YGGridTrackTypePoints, 43.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n3 = YGNodeNewWithConfig(config);
  YGNodeStyleSetBorder(n3, YGEdgeAll, 2.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n3, 0);
  YGNodeStyleSetGridTemplateRowsCount(n3, 0);
  YGNodeStyleSetGridAutoColumnsCount(n3, 2);
  YGNodeStyleSetGridAutoColumn(n3, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n3, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n3, 1);
  YGNodeStyleSetGridAutoRowMinMax(n3, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(n0, n3, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(n0, n3);
  YGNodeInsertChild(n2, n3, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, 190.0F, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 2.625F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDisplay(f0, YGDisplayGrid);
  YGNodeStyleSetGridTemplateColumnsCount(f0, 2);
  YGNodeStyleSetGridTemplateRowsCount(f0, 0);
  YGNodeStyleSetGridAutoColumnsCount(f0, 0);
  YGNodeStyleSetGridAutoRowsCount(f0, 2);
  YGNodeStyleSetGridTemplateColumn(f0, 0, YGGridTrackTypePoints, 20.0F);
  YGNodeStyleSetGridTemplateColumnMinMax(f0, 1, YGGridTrackTypePoints, 11.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoRowMinMax(f0, 0, YGGridTrackTypePoints, 11.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridAutoRow(f0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetGridTemplateColumnsCount(f1, 2);
  YGNodeStyleSetGridTemplateRowsCount(f1, 0);
  YGNodeStyleSetGridAutoColumnsCount(f1, 0);
  YGNodeStyleSetGridAutoRowsCount(f1, 1);
  YGNodeStyleSetGridTemplateColumn(f1, 0, YGGridTrackTypePoints, 89.0F);
  YGNodeStyleSetGridTemplateColumn(f1, 1, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridAutoRow(f1, 0, YGGridTrackTypePoints, 32.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetMargin(f2, YGEdgeEnd, 4.0F);
  YGNodeStyleSetGridColumnEnd(f2, 4);
  YGNodeStyleSetGridTemplateColumnsCount(f2, 2);
  YGNodeStyleSetGridTemplateRowsCount(f2, 2);
  YGNodeStyleSetGridAutoColumnsCount(f2, 1);
  YGNodeStyleSetGridAutoRowsCount(f2, 2);
  YGNodeStyleSetGridTemplateColumn(f2, 0, YGGridTrackTypePercent, 54.0F);
  YGNodeStyleSetGridTemplateColumnMinMax(f2, 1, YGGridTrackTypePoints, 22.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridTemplateRow(f2, 0, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateRow(f2, 1, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridAutoColumn(f2, 0, YGGridTrackTypePoints, 2.0F);
  YGNodeStyleSetGridAutoRow(f2, 0, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridAutoRowMinMax(f2, 1, YGGridTrackTypePoints, 43.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeRef f3 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetBorder(f3, YGEdgeAll, 2.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f3, 0);
  YGNodeStyleSetGridTemplateRowsCount(f3, 0);
  YGNodeStyleSetGridAutoColumnsCount(f3, 2);
  YGNodeStyleSetGridAutoRowsCount(f3, 1);
  YGNodeStyleSetGridAutoColumn(f3, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(f3, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowMinMax(f3, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeInsertChild(f2, f3, 0);
  YGNodeCalculateLayout(f0, 190.0F, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
  nacar::oracle::expectSameLayout(n3, f3, "node 3");
  nacar::oracle::expectFiniteLayout(n3, "live node 3");
  nacar::oracle::expectFiniteLayout(f3, "fresh node 3");
}
```

</details>

<details><summary>cluster mismatch left add (109 seeds), minimal steps 2</summary>

```cpp
// cluster mismatch left add (109 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster6) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(n0, YGFlexDirectionRowReverse);
  YGNodeStyleSetHeight(n0, 79.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 2);
  YGNodeStyleSetGridTemplateColumn(n0, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateColumn(n0, 1, YGGridTrackTypePercent, 5.0F);
  YGNodeStyleSetGridTemplateRowsCount(n0, 2);
  YGNodeStyleSetGridTemplateRowMinMax(n0, 0, YGGridTrackTypePoints, 5.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateRow(n0, 1, YGGridTrackTypePercent, 56.0F);
  YGNodeStyleSetGridAutoColumnsCount(n0, 1);
  YGNodeStyleSetGridAutoColumn(n0, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRowsCount(n0, 1);
  YGNodeStyleSetGridAutoRowMinMax(n0, 0, YGGridTrackTypePoints, 18.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 88.0F, .height = 24.0F};
  YGNodeStyleSetFlexBasis(n1, 42.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n1, 1);
  YGNodeStyleSetGridTemplateColumn(n1, 0, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateRowsCount(n1, 0);
  YGNodeStyleSetGridAutoColumnsCount(n1, 2);
  YGNodeStyleSetGridAutoColumn(n1, 0, YGGridTrackTypePoints, 48.0F);
  YGNodeStyleSetGridAutoColumn(n1, 1, YGGridTrackTypePercent, 42.0F);
  YGNodeStyleSetGridAutoRowsCount(n1, 2);
  YGNodeStyleSetGridAutoRow(n1, 0, YGGridTrackTypePoints, 45.0F);
  YGNodeStyleSetGridAutoRow(n1, 1, YGGridTrackTypePoints, 96.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n2, 0);
  YGNodeStyleSetGridTemplateRowsCount(n2, 0);
  YGNodeStyleSetGridAutoColumnsCount(n2, 2);
  YGNodeStyleSetGridAutoColumn(n2, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n2, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n2, 1);
  YGNodeStyleSetGridAutoRowMinMax(n2, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, 50.0F, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRowReverse);
  YGNodeStyleSetHeight(f0, 79.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f0, 2);
  YGNodeStyleSetGridTemplateRowsCount(f0, 2);
  YGNodeStyleSetGridAutoColumnsCount(f0, 1);
  YGNodeStyleSetGridAutoRowsCount(f0, 1);
  YGNodeStyleSetGridTemplateColumn(f0, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateColumn(f0, 1, YGGridTrackTypePercent, 5.0F);
  YGNodeStyleSetGridTemplateRowMinMax(f0, 0, YGGridTrackTypePoints, 5.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateRow(f0, 1, YGGridTrackTypePercent, 56.0F);
  YGNodeStyleSetGridAutoColumn(f0, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRowMinMax(f0, 0, YGGridTrackTypePoints, 18.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetFlexBasis(f1, 42.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f1, 1);
  YGNodeStyleSetGridTemplateRowsCount(f1, 0);
  YGNodeStyleSetGridAutoColumnsCount(f1, 2);
  YGNodeStyleSetGridAutoRowsCount(f1, 2);
  YGNodeStyleSetGridTemplateColumn(f1, 0, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridAutoColumn(f1, 0, YGGridTrackTypePoints, 48.0F);
  YGNodeStyleSetGridAutoColumn(f1, 1, YGGridTrackTypePercent, 42.0F);
  YGNodeStyleSetGridAutoRow(f1, 0, YGGridTrackTypePoints, 45.0F);
  YGNodeStyleSetGridAutoRow(f1, 1, YGGridTrackTypePoints, 96.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f2, 0);
  YGNodeStyleSetGridTemplateRowsCount(f2, 0);
  YGNodeStyleSetGridAutoColumnsCount(f2, 2);
  YGNodeStyleSetGridAutoRowsCount(f2, 1);
  YGNodeStyleSetGridAutoColumn(f2, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(f2, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowMinMax(f2, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, 50.0F, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster mismatch height move (106 seeds), minimal steps 3</summary>

```cpp
// cluster mismatch height move (106 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster7) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 2);
  YGNodeStyleSetGridTemplateColumnMinMax(n0, 0, YGGridTrackTypePoints, 3.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateColumnMinMax(n0, 1, YGGridTrackTypePoints, 26.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateRowsCount(n0, 2);
  YGNodeStyleSetGridTemplateRowMinMax(n0, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridTemplateRow(n0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoColumnsCount(n0, 0);
  YGNodeStyleSetGridAutoRowsCount(n0, 1);
  YGNodeStyleSetGridAutoRowMinMax(n0, 0, YGGridTrackTypePoints, 8.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 90.0F, .height = 23.0F};
  YGNodeStyleSetGridTemplateColumnsCount(n1, 2);
  YGNodeStyleSetGridTemplateColumn(n1, 0, YGGridTrackTypePoints, 10.0F);
  YGNodeStyleSetGridTemplateColumnMinMax(n1, 1, YGGridTrackTypePoints, 46.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridTemplateRowsCount(n1, 0);
  YGNodeStyleSetGridAutoColumnsCount(n1, 0);
  YGNodeStyleSetGridAutoRowsCount(n1, 0);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf2{};
  YGNodeSetMeasureFunc(n2, nacar::oracle::measureLeaf);
  YGNodeSetContext(n2, &leaf2);
  leaf2 = nacar::oracle::LeafParams{.width = 36.0F, .height = 3.0F};
  YGNodeStyleSetOrder(n2, 1);
  YGNodeStyleSetFlexBasisPercent(n2, 29.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n2, 1);
  YGNodeStyleSetGridTemplateColumn(n2, 0, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateRowsCount(n2, 2);
  YGNodeStyleSetGridTemplateRow(n2, 0, YGGridTrackTypePoints, 86.0F);
  YGNodeStyleSetGridTemplateRow(n2, 1, YGGridTrackTypePoints, 13.0F);
  YGNodeStyleSetGridAutoColumnsCount(n2, 2);
  YGNodeStyleSetGridAutoColumn(n2, 0, YGGridTrackTypePercent, 10.0F);
  YGNodeStyleSetGridAutoColumn(n2, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRowsCount(n2, 1);
  YGNodeStyleSetGridAutoRow(n2, 0, YGGridTrackTypePercent, 81.0F);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(n0, n1);
  YGNodeInsertChild(n0, n1, 1);
  YGNodeCalculateLayout(n0, YGUndefined, 25.0F, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f0, 2);
  YGNodeStyleSetGridTemplateRowsCount(f0, 2);
  YGNodeStyleSetGridAutoColumnsCount(f0, 0);
  YGNodeStyleSetGridAutoRowsCount(f0, 1);
  YGNodeStyleSetGridTemplateColumnMinMax(f0, 0, YGGridTrackTypePoints, 3.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateColumnMinMax(f0, 1, YGGridTrackTypePoints, 26.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateRowMinMax(f0, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridTemplateRow(f0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRowMinMax(f0, 0, YGGridTrackTypePoints, 8.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetGridTemplateColumnsCount(f1, 2);
  YGNodeStyleSetGridTemplateRowsCount(f1, 0);
  YGNodeStyleSetGridAutoColumnsCount(f1, 0);
  YGNodeStyleSetGridAutoRowsCount(f1, 0);
  YGNodeStyleSetGridTemplateColumn(f1, 0, YGGridTrackTypePoints, 10.0F);
  YGNodeStyleSetGridTemplateColumnMinMax(f1, 1, YGGridTrackTypePoints, 46.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f2, nacar::oracle::measureLeaf);
  YGNodeSetContext(f2, &leaf2);
  YGNodeStyleSetOrder(f2, 1);
  YGNodeStyleSetFlexBasisPercent(f2, 29.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f2, 1);
  YGNodeStyleSetGridTemplateRowsCount(f2, 2);
  YGNodeStyleSetGridAutoColumnsCount(f2, 2);
  YGNodeStyleSetGridAutoRowsCount(f2, 1);
  YGNodeStyleSetGridTemplateColumn(f2, 0, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateRow(f2, 0, YGGridTrackTypePoints, 86.0F);
  YGNodeStyleSetGridTemplateRow(f2, 1, YGGridTrackTypePoints, 13.0F);
  YGNodeStyleSetGridAutoColumn(f2, 0, YGGridTrackTypePercent, 10.0F);
  YGNodeStyleSetGridAutoColumn(f2, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRow(f2, 0, YGGridTrackTypePercent, 81.0F);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, YGUndefined, 25.0F, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster mismatch top none (98 seeds), minimal steps 3</summary>

```cpp
// cluster mismatch top none (98 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster8) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 2);
  YGNodeStyleSetGridTemplateColumn(n0, 0, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateColumn(n0, 1, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateRowsCount(n0, 2);
  YGNodeStyleSetGridTemplateRow(n0, 0, YGGridTrackTypePercent, 76.0F);
  YGNodeStyleSetGridTemplateRow(n0, 1, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridAutoColumnsCount(n0, 0);
  YGNodeStyleSetGridAutoRowsCount(n0, 1);
  YGNodeStyleSetGridAutoRow(n0, 0, YGGridTrackTypePoints, 32.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n1, 1);
  YGNodeStyleSetGridTemplateColumnMinMax(n1, 0, YGGridTrackTypePoints, 14.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateRowsCount(n1, 1);
  YGNodeStyleSetGridTemplateRow(n1, 0, YGGridTrackTypePercent, 54.0F);
  YGNodeStyleSetGridAutoColumnsCount(n1, 0);
  YGNodeStyleSetGridAutoRowsCount(n1, 0);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf2{};
  YGNodeSetMeasureFunc(n2, nacar::oracle::measureLeaf);
  YGNodeSetContext(n2, &leaf2);
  leaf2 = nacar::oracle::LeafParams{.width = 87.0F, .height = 8.0F};
  YGNodeStyleSetFlexBasis(n2, 57.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n2, 1);
  YGNodeStyleSetGridTemplateColumn(n2, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateRowsCount(n2, 0);
  YGNodeStyleSetGridAutoColumnsCount(n2, 1);
  YGNodeStyleSetGridAutoColumn(n2, 0, YGGridTrackTypePoints, 57.0F);
  YGNodeStyleSetGridAutoRowsCount(n2, 0);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, YGUndefined, 257.0F, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f0, 2);
  YGNodeStyleSetGridTemplateRowsCount(f0, 2);
  YGNodeStyleSetGridAutoColumnsCount(f0, 0);
  YGNodeStyleSetGridAutoRowsCount(f0, 1);
  YGNodeStyleSetGridTemplateColumn(f0, 0, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateColumn(f0, 1, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateRow(f0, 0, YGGridTrackTypePercent, 76.0F);
  YGNodeStyleSetGridTemplateRow(f0, 1, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridAutoRow(f0, 0, YGGridTrackTypePoints, 32.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f1, 1);
  YGNodeStyleSetGridTemplateRowsCount(f1, 1);
  YGNodeStyleSetGridAutoColumnsCount(f1, 0);
  YGNodeStyleSetGridAutoRowsCount(f1, 0);
  YGNodeStyleSetGridTemplateColumnMinMax(f1, 0, YGGridTrackTypePoints, 14.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateRow(f1, 0, YGGridTrackTypePercent, 54.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f2, nacar::oracle::measureLeaf);
  YGNodeSetContext(f2, &leaf2);
  YGNodeStyleSetFlexBasis(f2, 57.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f2, 1);
  YGNodeStyleSetGridTemplateRowsCount(f2, 0);
  YGNodeStyleSetGridAutoColumnsCount(f2, 1);
  YGNodeStyleSetGridAutoRowsCount(f2, 0);
  YGNodeStyleSetGridTemplateColumn(f2, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoColumn(f2, 0, YGGridTrackTypePoints, 57.0F);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, YGUndefined, 257.0F, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster mismatch top move (93 seeds), minimal steps 3</summary>

```cpp
// cluster mismatch top move (93 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster9) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 1);
  YGNodeStyleSetGridTemplateColumn(n0, 0, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridTemplateRowsCount(n0, 2);
  YGNodeStyleSetGridTemplateRow(n0, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateRow(n0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoColumnsCount(n0, 1);
  YGNodeStyleSetGridAutoColumn(n0, 0, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridAutoRowsCount(n0, 0);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n1, 2);
  YGNodeStyleSetGridTemplateColumn(n1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateColumn(n1, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateRowsCount(n1, 2);
  YGNodeStyleSetGridTemplateRow(n1, 0, YGGridTrackTypePercent, 23.0F);
  YGNodeStyleSetGridTemplateRowMinMax(n1, 1, YGGridTrackTypePoints, 41.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoColumnsCount(n1, 1);
  YGNodeStyleSetGridAutoColumn(n1, 0, YGGridTrackTypePoints, 58.0F);
  YGNodeStyleSetGridAutoRowsCount(n1, 1);
  YGNodeStyleSetGridAutoRow(n1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexBasis(n2, 18.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n2, 0);
  YGNodeStyleSetGridTemplateRowsCount(n2, 0);
  YGNodeStyleSetGridAutoColumnsCount(n2, 2);
  YGNodeStyleSetGridAutoColumnMinMax(n2, 0, YGGridTrackTypePoints, 6.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridAutoColumn(n2, 1, YGGridTrackTypePoints, 57.0F);
  YGNodeStyleSetGridAutoRowsCount(n2, 1);
  YGNodeStyleSetGridAutoRowMinMax(n2, 0, YGGridTrackTypePoints, 2.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(n0, n1);
  YGNodeInsertChild(n0, n1, 1);
  YGNodeCalculateLayout(n0, YGUndefined, 453.0F, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f0, 1);
  YGNodeStyleSetGridTemplateRowsCount(f0, 2);
  YGNodeStyleSetGridAutoColumnsCount(f0, 1);
  YGNodeStyleSetGridAutoRowsCount(f0, 0);
  YGNodeStyleSetGridTemplateColumn(f0, 0, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridTemplateRow(f0, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateRow(f0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoColumn(f0, 0, YGGridTrackTypeFr, 2.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f1, 2);
  YGNodeStyleSetGridTemplateRowsCount(f1, 2);
  YGNodeStyleSetGridAutoColumnsCount(f1, 1);
  YGNodeStyleSetGridAutoRowsCount(f1, 1);
  YGNodeStyleSetGridTemplateColumn(f1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateColumn(f1, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateRow(f1, 0, YGGridTrackTypePercent, 23.0F);
  YGNodeStyleSetGridTemplateRowMinMax(f1, 1, YGGridTrackTypePoints, 41.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoColumn(f1, 0, YGGridTrackTypePoints, 58.0F);
  YGNodeStyleSetGridAutoRow(f1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexBasis(f2, 18.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f2, 0);
  YGNodeStyleSetGridTemplateRowsCount(f2, 0);
  YGNodeStyleSetGridAutoColumnsCount(f2, 2);
  YGNodeStyleSetGridAutoRowsCount(f2, 1);
  YGNodeStyleSetGridAutoColumnMinMax(f2, 0, YGGridTrackTypePoints, 6.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridAutoColumn(f2, 1, YGGridTrackTypePoints, 57.0F);
  YGNodeStyleSetGridAutoRowMinMax(f2, 0, YGGridTrackTypePoints, 2.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, YGUndefined, 453.0F, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster nonfinite live-only width add (17 seeds), minimal steps 3</summary>

```cpp
// cluster nonfinite live-only width add (17 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster0) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 0);
  YGNodeStyleSetGridTemplateRowsCount(n0, 0);
  YGNodeStyleSetGridAutoColumnsCount(n0, 2);
  YGNodeStyleSetGridAutoColumn(n0, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n0, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n0, 1);
  YGNodeStyleSetGridAutoRowMinMax(n0, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(n1, YGDisplayNone);
  YGNodeStyleSetGridTemplateColumnsCount(n1, 2);
  YGNodeStyleSetGridTemplateColumn(n1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateColumn(n1, 1, YGGridTrackTypePercent, 51.0F);
  YGNodeStyleSetGridTemplateRowsCount(n1, 0);
  YGNodeStyleSetGridAutoColumnsCount(n1, 2);
  YGNodeStyleSetGridAutoColumn(n1, 0, YGGridTrackTypePercent, 13.0F);
  YGNodeStyleSetGridAutoColumn(n1, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRowsCount(n1, 0);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n2, 0);
  YGNodeStyleSetGridTemplateRowsCount(n2, 0);
  YGNodeStyleSetGridAutoColumnsCount(n2, 2);
  YGNodeStyleSetGridAutoColumn(n2, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n2, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n2, 1);
  YGNodeStyleSetGridAutoRowMinMax(n2, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(n1, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);
  YGNodeRef n3 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n3, 0);
  YGNodeStyleSetGridTemplateRowsCount(n3, 0);
  YGNodeStyleSetGridAutoColumnsCount(n3, 2);
  YGNodeStyleSetGridAutoColumn(n3, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n3, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n3, 1);
  YGNodeStyleSetGridAutoRowMinMax(n3, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(n2, n3, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f0, 0);
  YGNodeStyleSetGridTemplateRowsCount(f0, 0);
  YGNodeStyleSetGridAutoColumnsCount(f0, 2);
  YGNodeStyleSetGridAutoRowsCount(f0, 1);
  YGNodeStyleSetGridAutoColumn(f0, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(f0, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowMinMax(f0, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDisplay(f1, YGDisplayNone);
  YGNodeStyleSetGridTemplateColumnsCount(f1, 2);
  YGNodeStyleSetGridTemplateRowsCount(f1, 0);
  YGNodeStyleSetGridAutoColumnsCount(f1, 2);
  YGNodeStyleSetGridAutoRowsCount(f1, 0);
  YGNodeStyleSetGridTemplateColumn(f1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateColumn(f1, 1, YGGridTrackTypePercent, 51.0F);
  YGNodeStyleSetGridAutoColumn(f1, 0, YGGridTrackTypePercent, 13.0F);
  YGNodeStyleSetGridAutoColumn(f1, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f2, 0);
  YGNodeStyleSetGridTemplateRowsCount(f2, 0);
  YGNodeStyleSetGridAutoColumnsCount(f2, 2);
  YGNodeStyleSetGridAutoRowsCount(f2, 1);
  YGNodeStyleSetGridAutoColumn(f2, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(f2, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowMinMax(f2, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeRef f3 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f3, 0);
  YGNodeStyleSetGridTemplateRowsCount(f3, 0);
  YGNodeStyleSetGridAutoColumnsCount(f3, 2);
  YGNodeStyleSetGridAutoRowsCount(f3, 1);
  YGNodeStyleSetGridAutoColumn(f3, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(f3, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowMinMax(f3, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeInsertChild(f1, f2, 0);
  YGNodeInsertChild(f2, f3, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionRTL);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
  nacar::oracle::expectSameLayout(n3, f3, "node 3");
  nacar::oracle::expectFiniteLayout(n3, "live node 3");
  nacar::oracle::expectFiniteLayout(f3, "fresh node 3");
}
```

</details>

<details><summary>cluster nonfinite live-only width move (4 seeds), minimal steps 8</summary>

```cpp
// cluster nonfinite live-only width move (4 seeds), minimal steps 8
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster1) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 0);
  YGNodeStyleSetGridTemplateRowsCount(n0, 0);
  YGNodeStyleSetGridAutoColumnsCount(n0, 2);
  YGNodeStyleSetGridAutoColumn(n0, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n0, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n0, 1);
  YGNodeStyleSetGridAutoRowMinMax(n0, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n1, 0);
  YGNodeStyleSetGridTemplateRowsCount(n1, 0);
  YGNodeStyleSetGridAutoColumnsCount(n1, 2);
  YGNodeStyleSetGridAutoColumn(n1, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n1, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n1, 1);
  YGNodeStyleSetGridAutoRowMinMax(n1, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n2, 0);
  YGNodeStyleSetGridTemplateRowsCount(n2, 0);
  YGNodeStyleSetGridAutoColumnsCount(n2, 2);
  YGNodeStyleSetGridAutoColumn(n2, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n2, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n2, 1);
  YGNodeStyleSetGridAutoRowMinMax(n2, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(n0, n1);
  YGNodeInsertChild(n2, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetDisplay(n2, YGDisplayNone);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n3 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n3, 0);
  YGNodeStyleSetGridTemplateRowsCount(n3, 0);
  YGNodeStyleSetGridAutoColumnsCount(n3, 2);
  YGNodeStyleSetGridAutoColumn(n3, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n3, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n3, 1);
  YGNodeStyleSetGridAutoRowMinMax(n3, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(n1, n3, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n4 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n4, 0);
  YGNodeStyleSetGridTemplateRowsCount(n4, 0);
  YGNodeStyleSetGridAutoColumnsCount(n4, 2);
  YGNodeStyleSetGridAutoColumn(n4, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(n4, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowsCount(n4, 1);
  YGNodeStyleSetGridAutoRowMinMax(n4, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(n3, n4, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);
  YGNodeRemoveChild(n3, n4);
  YGNodeInsertChild(n3, n4, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f0, 0);
  YGNodeStyleSetGridTemplateRowsCount(f0, 0);
  YGNodeStyleSetGridAutoColumnsCount(f0, 2);
  YGNodeStyleSetGridAutoRowsCount(f0, 1);
  YGNodeStyleSetGridAutoColumn(f0, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(f0, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowMinMax(f0, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f1, 0);
  YGNodeStyleSetGridTemplateRowsCount(f1, 0);
  YGNodeStyleSetGridAutoColumnsCount(f1, 2);
  YGNodeStyleSetGridAutoRowsCount(f1, 1);
  YGNodeStyleSetGridAutoColumn(f1, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(f1, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowMinMax(f1, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDisplay(f2, YGDisplayNone);
  YGNodeStyleSetGridTemplateColumnsCount(f2, 0);
  YGNodeStyleSetGridTemplateRowsCount(f2, 0);
  YGNodeStyleSetGridAutoColumnsCount(f2, 2);
  YGNodeStyleSetGridAutoRowsCount(f2, 1);
  YGNodeStyleSetGridAutoColumn(f2, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(f2, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowMinMax(f2, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeRef f3 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f3, 0);
  YGNodeStyleSetGridTemplateRowsCount(f3, 0);
  YGNodeStyleSetGridAutoColumnsCount(f3, 2);
  YGNodeStyleSetGridAutoRowsCount(f3, 1);
  YGNodeStyleSetGridAutoColumn(f3, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(f3, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowMinMax(f3, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeRef f4 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f4, 0);
  YGNodeStyleSetGridTemplateRowsCount(f4, 0);
  YGNodeStyleSetGridAutoColumnsCount(f4, 2);
  YGNodeStyleSetGridAutoRowsCount(f4, 1);
  YGNodeStyleSetGridAutoColumn(f4, 0, YGGridTrackTypePercent, 19.0F);
  YGNodeStyleSetGridAutoColumn(f4, 1, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoRowMinMax(f4, 0, YGGridTrackTypePoints, 38.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f1, f3, 0);
  YGNodeInsertChild(f2, f1, 0);
  YGNodeInsertChild(f3, f4, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionRTL);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
  nacar::oracle::expectSameLayout(n3, f3, "node 3");
  nacar::oracle::expectFiniteLayout(n3, "live node 3");
  nacar::oracle::expectFiniteLayout(f3, "fresh node 3");
  nacar::oracle::expectSameLayout(n4, f4, "node 4");
  nacar::oracle::expectFiniteLayout(n4, "live node 4");
  nacar::oracle::expectFiniteLayout(f4, "fresh node 4");
}
```

</details>

<details><summary>cluster nonfinite both left move (2 seeds), minimal steps 2</summary>

```cpp
// cluster nonfinite both left move (2 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster2) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDirection(n0, YGDirectionLTR);
  YGNodeStyleSetFlexDirection(n0, YGFlexDirectionRow);
  YGNodeStyleSetWidth(n0, 89.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 2);
  YGNodeStyleSetGridTemplateColumn(n0, 0, YGGridTrackTypePercent, 30.0F);
  YGNodeStyleSetGridTemplateColumn(n0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateRowsCount(n0, 1);
  YGNodeStyleSetGridTemplateRow(n0, 0, YGGridTrackTypePercent, 55.0F);
  YGNodeStyleSetGridAutoColumnsCount(n0, 0);
  YGNodeStyleSetGridAutoRowsCount(n0, 0);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetMarginAuto(n1, YGEdgeLeft);
  YGNodeStyleSetMargin(n1, YGEdgeEnd, 7.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n1, 2);
  YGNodeStyleSetGridTemplateColumnMinMax(n1, 0, YGGridTrackTypePoints, 41.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateColumn(n1, 1, YGGridTrackTypePoints, 2.0F);
  YGNodeStyleSetGridTemplateRowsCount(n1, 0);
  YGNodeStyleSetGridAutoColumnsCount(n1, 1);
  YGNodeStyleSetGridAutoColumnMinMax(n1, 0, YGGridTrackTypePoints, 27.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoRowsCount(n1, 2);
  YGNodeStyleSetGridAutoRow(n1, 0, YGGridTrackTypePercent, 82.0F);
  YGNodeStyleSetGridAutoRow(n1, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(n0, n1);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDirection(f0, YGDirectionLTR);
  YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRow);
  YGNodeStyleSetWidth(f0, 89.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f0, 2);
  YGNodeStyleSetGridTemplateRowsCount(f0, 1);
  YGNodeStyleSetGridAutoColumnsCount(f0, 0);
  YGNodeStyleSetGridAutoRowsCount(f0, 0);
  YGNodeStyleSetGridTemplateColumn(f0, 0, YGGridTrackTypePercent, 30.0F);
  YGNodeStyleSetGridTemplateColumn(f0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateRow(f0, 0, YGGridTrackTypePercent, 55.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetMarginAuto(f1, YGEdgeLeft);
  YGNodeStyleSetMargin(f1, YGEdgeEnd, 7.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f1, 2);
  YGNodeStyleSetGridTemplateRowsCount(f1, 0);
  YGNodeStyleSetGridAutoColumnsCount(f1, 1);
  YGNodeStyleSetGridAutoRowsCount(f1, 2);
  YGNodeStyleSetGridTemplateColumnMinMax(f1, 0, YGGridTrackTypePoints, 41.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateColumn(f1, 1, YGGridTrackTypePoints, 2.0F);
  YGNodeStyleSetGridAutoColumnMinMax(f1, 0, YGGridTrackTypePoints, 27.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoRow(f1, 0, YGGridTrackTypePercent, 82.0F);
  YGNodeStyleSetGridAutoRow(f1, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionRTL);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>

<details><summary>cluster nonfinite both left restyle:BoxSizing (1 seeds), minimal steps 2</summary>

```cpp
// cluster nonfinite both left restyle:BoxSizing (1 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster3) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDirection(n0, YGDirectionRTL);
  YGNodeStyleSetFlexDirection(n0, YGFlexDirectionRowReverse);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 0);
  YGNodeStyleSetGridTemplateRowsCount(n0, 2);
  YGNodeStyleSetGridTemplateRow(n0, 0, YGGridTrackTypePoints, 16.0F);
  YGNodeStyleSetGridTemplateRow(n0, 1, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoColumnsCount(n0, 2);
  YGNodeStyleSetGridAutoColumnMinMax(n0, 0, YGGridTrackTypePoints, 35.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridAutoColumn(n0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRowsCount(n0, 1);
  YGNodeStyleSetGridAutoRow(n0, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 21.0F, .height = 9.0F};
  YGNodeStyleSetMargin(n1, YGEdgeRight, 3.0F);
  YGNodeStyleSetMargin(n1, YGEdgeStart, 2.0F);
  YGNodeStyleSetMarginAuto(n1, YGEdgeAll);
  YGNodeStyleSetGridTemplateColumnsCount(n1, 0);
  YGNodeStyleSetGridTemplateRowsCount(n1, 0);
  YGNodeStyleSetGridAutoColumnsCount(n1, 1);
  YGNodeStyleSetGridAutoColumn(n1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRowsCount(n1, 1);
  YGNodeStyleSetGridAutoRow(n1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, 88.0F, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDirection(f0, YGDirectionRTL);
  YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRowReverse);
  YGNodeStyleSetGridTemplateColumnsCount(f0, 0);
  YGNodeStyleSetGridTemplateRowsCount(f0, 2);
  YGNodeStyleSetGridAutoColumnsCount(f0, 2);
  YGNodeStyleSetGridAutoRowsCount(f0, 1);
  YGNodeStyleSetGridTemplateRow(f0, 0, YGGridTrackTypePoints, 16.0F);
  YGNodeStyleSetGridTemplateRow(f0, 1, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoColumnMinMax(f0, 0, YGGridTrackTypePoints, 35.0F, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridAutoColumn(f0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRow(f0, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetMargin(f1, YGEdgeRight, 3.0F);
  YGNodeStyleSetMargin(f1, YGEdgeStart, 2.0F);
  YGNodeStyleSetMarginAuto(f1, YGEdgeAll);
  YGNodeStyleSetGridTemplateColumnsCount(f1, 0);
  YGNodeStyleSetGridTemplateRowsCount(f1, 0);
  YGNodeStyleSetGridAutoColumnsCount(f1, 1);
  YGNodeStyleSetGridAutoRowsCount(f1, 1);
  YGNodeStyleSetGridAutoColumn(f1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRow(f1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, 88.0F, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>

<details><summary>cluster nonfinite both left restyle:GridRowStart (1 seeds), minimal steps 2</summary>

```cpp
// cluster nonfinite both left restyle:GridRowStart (1 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster4) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDirection(n0, YGDirectionRTL);
  YGNodeStyleSetFlexDirection(n0, YGFlexDirectionRow);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 0);
  YGNodeStyleSetGridTemplateRowsCount(n0, 1);
  YGNodeStyleSetGridTemplateRow(n0, 0, YGGridTrackTypePoints, 94.0F);
  YGNodeStyleSetGridAutoColumnsCount(n0, 2);
  YGNodeStyleSetGridAutoColumnMinMax(n0, 0, YGGridTrackTypePoints, 34.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridAutoColumn(n0, 1, YGGridTrackTypePercent, 4.0F);
  YGNodeStyleSetGridAutoRowsCount(n0, 2);
  YGNodeStyleSetGridAutoRowMinMax(n0, 0, YGGridTrackTypePoints, 25.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoRow(n0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetMarginAuto(n1, YGEdgeRight);
  YGNodeStyleSetMargin(n1, YGEdgeEnd, 7.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n1, 2);
  YGNodeStyleSetGridTemplateColumn(n1, 0, YGGridTrackTypePercent, 26.0F);
  YGNodeStyleSetGridTemplateColumnMinMax(n1, 1, YGGridTrackTypePoints, 32.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateRowsCount(n1, 2);
  YGNodeStyleSetGridTemplateRowMinMax(n1, 0, YGGridTrackTypePoints, 11.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateRow(n1, 1, YGGridTrackTypePoints, 35.0F);
  YGNodeStyleSetGridAutoColumnsCount(n1, 1);
  YGNodeStyleSetGridAutoColumn(n1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoRowsCount(n1, 0);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, 186.0F, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDirection(f0, YGDirectionRTL);
  YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRow);
  YGNodeStyleSetGridTemplateColumnsCount(f0, 0);
  YGNodeStyleSetGridTemplateRowsCount(f0, 1);
  YGNodeStyleSetGridAutoColumnsCount(f0, 2);
  YGNodeStyleSetGridAutoRowsCount(f0, 2);
  YGNodeStyleSetGridTemplateRow(f0, 0, YGGridTrackTypePoints, 94.0F);
  YGNodeStyleSetGridAutoColumnMinMax(f0, 0, YGGridTrackTypePoints, 34.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridAutoColumn(f0, 1, YGGridTrackTypePercent, 4.0F);
  YGNodeStyleSetGridAutoRowMinMax(f0, 0, YGGridTrackTypePoints, 25.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoRow(f0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetMarginAuto(f1, YGEdgeRight);
  YGNodeStyleSetMargin(f1, YGEdgeEnd, 7.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f1, 2);
  YGNodeStyleSetGridTemplateRowsCount(f1, 2);
  YGNodeStyleSetGridAutoColumnsCount(f1, 1);
  YGNodeStyleSetGridAutoRowsCount(f1, 0);
  YGNodeStyleSetGridTemplateColumn(f1, 0, YGGridTrackTypePercent, 26.0F);
  YGNodeStyleSetGridTemplateColumnMinMax(f1, 1, YGGridTrackTypePoints, 32.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateRowMinMax(f1, 0, YGGridTrackTypePoints, 11.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateRow(f1, 1, YGGridTrackTypePoints, 35.0F);
  YGNodeStyleSetGridAutoColumn(f1, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, 186.0F, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>

<details><summary>cluster nonfinite both width restyle:JustifySelf (1 seeds), minimal steps 4</summary>

```cpp
// cluster nonfinite both width restyle:JustifySelf (1 seeds), minimal steps 4
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster5) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetMinHeight(n0, 76.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n0, 2);
  YGNodeStyleSetGridTemplateColumn(n0, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateColumn(n0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateRowsCount(n0, 0);
  YGNodeStyleSetGridAutoColumnsCount(n0, 2);
  YGNodeStyleSetGridAutoColumn(n0, 0, YGGridTrackTypePercent, 37.0F);
  YGNodeStyleSetGridAutoColumn(n0, 1, YGGridTrackTypePoints, 8.0F);
  YGNodeStyleSetGridAutoRowsCount(n0, 2);
  YGNodeStyleSetGridAutoRow(n0, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoRow(n0, 1, YGGridTrackTypeFr, 3.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexGrow(n1, 1.0F);
  YGNodeStyleSetHeight(n1, 95.0F);
  YGNodeStyleSetMaxHeight(n1, 41.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n1, 0);
  YGNodeStyleSetGridTemplateRowsCount(n1, 0);
  YGNodeStyleSetGridAutoColumnsCount(n1, 2);
  YGNodeStyleSetGridAutoColumn(n1, 0, YGGridTrackTypePercent, 15.0F);
  YGNodeStyleSetGridAutoColumnMinMax(n1, 1, YGGridTrackTypePoints, 8.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridAutoRowsCount(n1, 1);
  YGNodeStyleSetGridAutoRow(n1, 0, YGGridTrackTypePoints, 5.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetGridTemplateColumnsCount(n2, 1);
  YGNodeStyleSetGridTemplateColumn(n2, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateRowsCount(n2, 2);
  YGNodeStyleSetGridTemplateRowMinMax(n2, 0, YGGridTrackTypePoints, 16.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateRow(n2, 1, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridAutoColumnsCount(n2, 2);
  YGNodeStyleSetGridAutoColumn(n2, 0, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoColumn(n2, 1, YGGridTrackTypePercent, 3.0F);
  YGNodeStyleSetGridAutoRowsCount(n2, 1);
  YGNodeStyleSetGridAutoRow(n2, 0, YGGridTrackTypeFr, 1.0F);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n3 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexGrow(n3, 2.0F);
  YGNodeStyleSetAspectRatio(n3, 2.0F);
  YGNodeStyleSetMinHeightPercent(n3, 34.0F);
  YGNodeStyleSetGridTemplateColumnsCount(n3, 1);
  YGNodeStyleSetGridTemplateColumn(n3, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateRowsCount(n3, 1);
  YGNodeStyleSetGridTemplateRow(n3, 0, YGGridTrackTypePercent, 80.0F);
  YGNodeStyleSetGridAutoColumnsCount(n3, 2);
  YGNodeStyleSetGridAutoColumnMinMax(n3, 0, YGGridTrackTypePoints, 26.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoColumn(n3, 1, YGGridTrackTypePoints, 79.0F);
  YGNodeStyleSetGridAutoRowsCount(n3, 1);
  YGNodeStyleSetGridAutoRow(n3, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeInsertChild(n0, n3, 0);
  YGNodeCalculateLayout(n0, 189.0F, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetMinHeight(f0, 76.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f0, 2);
  YGNodeStyleSetGridTemplateRowsCount(f0, 0);
  YGNodeStyleSetGridAutoColumnsCount(f0, 2);
  YGNodeStyleSetGridAutoRowsCount(f0, 2);
  YGNodeStyleSetGridTemplateColumn(f0, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateColumn(f0, 1, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridAutoColumn(f0, 0, YGGridTrackTypePercent, 37.0F);
  YGNodeStyleSetGridAutoColumn(f0, 1, YGGridTrackTypePoints, 8.0F);
  YGNodeStyleSetGridAutoRow(f0, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoRow(f0, 1, YGGridTrackTypeFr, 3.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexGrow(f1, 1.0F);
  YGNodeStyleSetHeight(f1, 95.0F);
  YGNodeStyleSetMaxHeight(f1, 41.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f1, 0);
  YGNodeStyleSetGridTemplateRowsCount(f1, 0);
  YGNodeStyleSetGridAutoColumnsCount(f1, 2);
  YGNodeStyleSetGridAutoRowsCount(f1, 1);
  YGNodeStyleSetGridAutoColumn(f1, 0, YGGridTrackTypePercent, 15.0F);
  YGNodeStyleSetGridAutoColumnMinMax(f1, 1, YGGridTrackTypePoints, 8.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridAutoRow(f1, 0, YGGridTrackTypePoints, 5.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetGridTemplateColumnsCount(f2, 1);
  YGNodeStyleSetGridTemplateRowsCount(f2, 2);
  YGNodeStyleSetGridAutoColumnsCount(f2, 2);
  YGNodeStyleSetGridAutoRowsCount(f2, 1);
  YGNodeStyleSetGridTemplateColumn(f2, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridTemplateRowMinMax(f2, 0, YGGridTrackTypePoints, 16.0F, YGGridTrackTypeFr, 2.0F);
  YGNodeStyleSetGridTemplateRow(f2, 1, YGGridTrackTypeFr, 1.0F);
  YGNodeStyleSetGridAutoColumn(f2, 0, YGGridTrackTypePoints, 49.0F);
  YGNodeStyleSetGridAutoColumn(f2, 1, YGGridTrackTypePercent, 3.0F);
  YGNodeStyleSetGridAutoRow(f2, 0, YGGridTrackTypeFr, 1.0F);
  YGNodeRef f3 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexGrow(f3, 2.0F);
  YGNodeStyleSetAspectRatio(f3, 2.0F);
  YGNodeStyleSetMinHeightPercent(f3, 34.0F);
  YGNodeStyleSetGridTemplateColumnsCount(f3, 1);
  YGNodeStyleSetGridTemplateRowsCount(f3, 1);
  YGNodeStyleSetGridAutoColumnsCount(f3, 2);
  YGNodeStyleSetGridAutoRowsCount(f3, 1);
  YGNodeStyleSetGridTemplateColumn(f3, 0, YGGridTrackTypeAuto, 0.0F);
  YGNodeStyleSetGridTemplateRow(f3, 0, YGGridTrackTypePercent, 80.0F);
  YGNodeStyleSetGridAutoColumnMinMax(f3, 0, YGGridTrackTypePoints, 26.0F, YGGridTrackTypeFr, 3.0F);
  YGNodeStyleSetGridAutoColumn(f3, 1, YGGridTrackTypePoints, 79.0F);
  YGNodeStyleSetGridAutoRow(f3, 0, YGGridTrackTypeFr, 3.0F);
  YGNodeInsertChild(f0, f3, 0);
  YGNodeInsertChild(f0, f2, 1);
  YGNodeInsertChild(f0, f1, 2);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
  nacar::oracle::expectSameLayout(n3, f3, "node 3");
  nacar::oracle::expectFiniteLayout(n3, "live node 3");
  nacar::oracle::expectFiniteLayout(f3, "fresh node 3");
}
```

</details>

### v3.2.2 flex pass

<details><summary>cluster mismatch width none (391 seeds), minimal steps 2</summary>

```cpp
// cluster mismatch width none (391 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster0) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 2.625F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetBorder(n0, YGEdgeRight, 1.0F);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 2.625F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetBorder(f0, YGEdgeRight, 1.0F);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
}
```

</details>

<details><summary>cluster mismatch height none (310 seeds), minimal steps 2</summary>

```cpp
// cluster mismatch height none (310 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster1) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 46.0F, .height = 22.0F};
  YGNodeStyleSetWidth(n1, 74.0F);
  YGNodeStyleSetPaddingPercent(n1, YGEdgeBottom, 40.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, 417.0F, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetWidth(f1, 74.0F);
  YGNodeStyleSetPaddingPercent(f1, YGEdgeBottom, 40.0F);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>

<details><summary>cluster mismatch height add (308 seeds), minimal steps 2</summary>

```cpp
// cluster mismatch height add (308 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster2) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetAspectRatio(n1, 2.0F);
  YGNodeStyleSetWidth(n1, 41.0F);
  YGNodeStyleSetMaxHeight(n1, 14.0F);
  YGNodeStyleSetPaddingPercent(n1, YGEdgeTop, 97.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, 205.0F, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetAspectRatio(f1, 2.0F);
  YGNodeStyleSetWidth(f1, 41.0F);
  YGNodeStyleSetMaxHeight(f1, 14.0F);
  YGNodeStyleSetPaddingPercent(f1, YGEdgeTop, 97.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, 205.0F, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster mismatch left none (270 seeds), minimal steps 2</summary>

```cpp
// cluster mismatch left none (270 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster3) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexWrap(n0, YGWrapWrapReverse);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 41.0F, .height = 20.0F};
  YGNodeStyleSetWidth(n1, 40.0F);
  YGNodeStyleSetMaxHeight(n1, 26.0F);
  YGNodeStyleSetPaddingPercent(n1, YGEdgeHorizontal, 97.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, 240.0F, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexWrap(f0, YGWrapWrapReverse);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetWidth(f1, 40.0F);
  YGNodeStyleSetMaxHeight(f1, 26.0F);
  YGNodeStyleSetPaddingPercent(f1, YGEdgeHorizontal, 97.0F);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, 240.0F, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>

<details><summary>cluster mismatch width add (251 seeds), minimal steps 3</summary>

```cpp
// cluster mismatch width add (251 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster4) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetAlignItems(n0, YGAlignBaseline);
  YGNodeStyleSetMargin(n0, YGEdgeHorizontal, 8.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 7.0F, .height = 22.0F};
  YGNodeStyleSetMaxWidth(n1, 72.0F);
  YGNodeStyleSetMarginPercent(n1, YGEdgeLeft, 77.0F);
  YGNodeStyleSetPadding(n1, YGEdgeHorizontal, 8.0F);
  YGNodeStyleSetBorder(n1, YGEdgeAll, 3.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeCalculateLayout(n0, 130.0F, YGUndefined, YGDirectionRTL);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetAlignItems(f0, YGAlignBaseline);
  YGNodeStyleSetMargin(f0, YGEdgeHorizontal, 8.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetMaxWidth(f1, 72.0F);
  YGNodeStyleSetMarginPercent(f1, YGEdgeLeft, 77.0F);
  YGNodeStyleSetPadding(f1, YGEdgeHorizontal, 8.0F);
  YGNodeStyleSetBorder(f1, YGEdgeAll, 3.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionRTL);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster mismatch width move (243 seeds), minimal steps 3</summary>

```cpp
// cluster mismatch width move (243 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster5) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 5.0F, .height = 9.0F};
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf2{};
  YGNodeSetMeasureFunc(n2, nacar::oracle::measureLeaf);
  YGNodeSetContext(n2, &leaf2);
  leaf2 = nacar::oracle::LeafParams{.width = 34.0F, .height = 8.0F};
  YGNodeStyleSetWidth(n2, 57.0F);
  YGNodeStyleSetPaddingPercent(n2, YGEdgeHorizontal, 76.0F);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, 229.0F, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(n0, n1);
  YGNodeInsertChild(n0, n1, 1);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f2, nacar::oracle::measureLeaf);
  YGNodeSetContext(f2, &leaf2);
  YGNodeStyleSetWidth(f2, 57.0F);
  YGNodeStyleSetPaddingPercent(f2, YGEdgeHorizontal, 76.0F);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster mismatch left add (224 seeds), minimal steps 2</summary>

```cpp
// cluster mismatch left add (224 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster6) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 42.0F, .height = 8.0F};
  YGNodeStyleSetMinHeight(n1, 91.0F);
  YGNodeStyleSetMargin(n1, YGEdgeLeft, 3.0F);
  YGNodeStyleSetMarginAuto(n1, YGEdgeRight);
  YGNodeStyleSetPaddingPercent(n1, YGEdgeLeft, 99.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, 283.0F, YGUndefined, YGDirectionRTL);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetMinHeight(f1, 91.0F);
  YGNodeStyleSetMargin(f1, YGEdgeLeft, 3.0F);
  YGNodeStyleSetMarginAuto(f1, YGEdgeRight);
  YGNodeStyleSetPaddingPercent(f1, YGEdgeLeft, 99.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, 283.0F, YGUndefined, YGDirectionRTL);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster mismatch width remeasure (209 seeds), minimal steps 2</summary>

```cpp
// cluster mismatch width remeasure (209 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster7) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 2.625F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetBorder(n0, YGEdgeRight, 1.0F);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 2.625F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetBorder(f0, YGEdgeRight, 1.0F);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionRTL);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
}
```

</details>

<details><summary>cluster mismatch top add (196 seeds), minimal steps 3</summary>

```cpp
// cluster mismatch top add (196 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster8) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetHeight(n0, 75.0F);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 78.0F, .height = 12.0F};
  YGNodeStyleSetFlexGrow(n1, 1.0F);
  YGNodeStyleSetFlexBasis(n1, 69.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetFlexShrink(n1, 1.0F);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexShrink(n2, 1.0F);
  YGNodeStyleSetFlexBasis(n2, 83.0F);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetHeight(f0, 75.0F);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetFlexGrow(f1, 1.0F);
  YGNodeStyleSetFlexShrink(f1, 1.0F);
  YGNodeStyleSetFlexBasis(f1, 69.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexShrink(f2, 1.0F);
  YGNodeStyleSetFlexBasis(f2, 83.0F);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
}
```

</details>

<details><summary>cluster mismatch top none (186 seeds), minimal steps 2</summary>

```cpp
// cluster mismatch top none (186 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, mismatchCluster9) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetMaxHeight(n0, 62.0F);
  YGNodeStyleSetPositionPercent(n0, YGEdgeTop, 14.0F);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);
  YGNodeCalculateLayout(n0, YGUndefined, 387.0F, YGDirectionRTL);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetMaxHeight(f0, 62.0F);
  YGNodeStyleSetPositionPercent(f0, YGEdgeTop, 14.0F);
  YGNodeCalculateLayout(f0, YGUndefined, 387.0F, YGDirectionRTL);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
}
```

</details>

<details><summary>cluster nonfinite both left add (279 seeds), minimal steps 1</summary>

```cpp
// cluster nonfinite both left add (279 seeds), minimal steps 1
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster0) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexWrap(n0, YGWrapWrapReverse);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 65.0F, .height = 8.0F};
  YGNodeStyleSetDisplay(n1, YGDisplayNone);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexWrap(f0, YGWrapWrapReverse);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetDisplay(f1, YGDisplayNone);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>

<details><summary>cluster nonfinite both top add (122 seeds), minimal steps 1</summary>

```cpp
// cluster nonfinite both top add (122 seeds), minimal steps 1
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster1) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(n0, YGFlexDirectionRow);
  YGNodeStyleSetFlexWrap(n0, YGWrapWrapReverse);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(n1, YGDisplayNone);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRow);
  YGNodeStyleSetFlexWrap(f0, YGWrapWrapReverse);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDisplay(f1, YGDisplayNone);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>

<details><summary>cluster nonfinite both left move (72 seeds), minimal steps 2</summary>

```cpp
// cluster nonfinite both left move (72 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster2) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexWrap(n0, YGWrapWrapReverse);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 6.0F, .height = 9.0F};
  YGNodeStyleSetDisplay(n1, YGDisplayNone);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);
  YGNodeRemoveChild(n0, n1);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexWrap(f0, YGWrapWrapReverse);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetDisplay(f1, YGDisplayNone);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>

<details><summary>cluster nonfinite live-only width add (27 seeds), minimal steps 8</summary>

```cpp
// cluster nonfinite live-only width add (27 seeds), minimal steps 8
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster3) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n3 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n3, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n4 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(n4, YGDisplayNone);
  YGNodeInsertChild(n0, n4, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n5 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n5, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n6 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n4, n6, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(n0, n1);
  YGNodeInsertChild(n0, n1, 3);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);
  YGNodeRef n7 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n6, n7, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f3 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f4 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDisplay(f4, YGDisplayNone);
  YGNodeRef f5 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f6 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f7 = YGNodeNewWithConfig(freshConfig);
  YGNodeInsertChild(f0, f5, 0);
  YGNodeInsertChild(f0, f4, 1);
  YGNodeInsertChild(f0, f3, 2);
  YGNodeInsertChild(f0, f1, 3);
  YGNodeInsertChild(f0, f2, 4);
  YGNodeInsertChild(f4, f6, 0);
  YGNodeInsertChild(f6, f7, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionRTL);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
  nacar::oracle::expectSameLayout(n3, f3, "node 3");
  nacar::oracle::expectFiniteLayout(n3, "live node 3");
  nacar::oracle::expectFiniteLayout(f3, "fresh node 3");
  nacar::oracle::expectSameLayout(n4, f4, "node 4");
  nacar::oracle::expectFiniteLayout(n4, "live node 4");
  nacar::oracle::expectFiniteLayout(f4, "fresh node 4");
  nacar::oracle::expectSameLayout(n5, f5, "node 5");
  nacar::oracle::expectFiniteLayout(n5, "live node 5");
  nacar::oracle::expectFiniteLayout(f5, "fresh node 5");
  nacar::oracle::expectSameLayout(n6, f6, "node 6");
  nacar::oracle::expectFiniteLayout(n6, "live node 6");
  nacar::oracle::expectFiniteLayout(f6, "fresh node 6");
  nacar::oracle::expectSameLayout(n7, f7, "node 7");
  nacar::oracle::expectFiniteLayout(n7, "live node 7");
  nacar::oracle::expectFiniteLayout(f7, "fresh node 7");
}
```

</details>

<details><summary>cluster nonfinite both left remeasure (20 seeds), minimal steps 2</summary>

```cpp
// cluster nonfinite both left remeasure (20 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster4) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexWrap(n0, YGWrapWrapReverse);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 36.0F, .height = 23.0F};
  YGNodeStyleSetDisplay(n1, YGDisplayNone);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);
  leaf1 = nacar::oracle::LeafParams{.width = 74.0F, .height = 3.0F};
  YGNodeMarkDirty(n1);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexWrap(f0, YGWrapWrapReverse);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetDisplay(f1, YGDisplayNone);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>

<details><summary>cluster nonfinite both left restyle:Display (19 seeds), minimal steps 4</summary>

```cpp
// cluster nonfinite both left restyle:Display (19 seeds), minimal steps 4
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster5) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexWrap(n1, YGWrapWrapReverse);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n3 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n1, n3, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetDisplay(n3, YGDisplayNone);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexWrap(f1, YGWrapWrapReverse);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f3 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDisplay(f3, YGDisplayNone);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeInsertChild(f1, f3, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
  nacar::oracle::expectSameLayout(n3, f3, "node 3");
  nacar::oracle::expectFiniteLayout(n3, "live node 3");
  nacar::oracle::expectFiniteLayout(f3, "fresh node 3");
}
```

</details>

<details><summary>cluster nonfinite both top move (19 seeds), minimal steps 4</summary>

```cpp
// cluster nonfinite both top move (19 seeds), minimal steps 4
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster6) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexDirection(n0, YGFlexDirectionRow);
  YGNodeStyleSetAlignItems(n0, YGAlignBaseline);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 74.0F, .height = 16.0F};
  YGNodeStyleSetDisplay(n1, YGDisplayNone);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n3 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n3, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRemoveChild(n0, n1);
  YGNodeInsertChild(n2, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexDirection(f0, YGFlexDirectionRow);
  YGNodeStyleSetAlignItems(f0, YGAlignBaseline);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetDisplay(f1, YGDisplayNone);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f3 = YGNodeNewWithConfig(freshConfig);
  YGNodeInsertChild(f0, f3, 0);
  YGNodeInsertChild(f0, f2, 1);
  YGNodeInsertChild(f2, f1, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
  nacar::oracle::expectSameLayout(n3, f3, "node 3");
  nacar::oracle::expectFiniteLayout(n3, "live node 3");
  nacar::oracle::expectFiniteLayout(f3, "fresh node 3");
}
```

</details>

<details><summary>cluster nonfinite both left none (14 seeds), minimal steps 3</summary>

```cpp
// cluster nonfinite both left none (14 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster7) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeStyleSetFlexWrap(n0, YGWrapWrapReverse);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  nacar::oracle::LeafParams leaf1{};
  YGNodeSetMeasureFunc(n1, nacar::oracle::measureLeaf);
  YGNodeSetContext(n1, &leaf1);
  leaf1 = nacar::oracle::LeafParams{.width = 62.0F, .height = 1.0F};
  YGNodeStyleSetDisplay(n1, YGDisplayNone);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionRTL);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexWrap(f0, YGWrapWrapReverse);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeSetMeasureFunc(f1, nacar::oracle::measureLeaf);
  YGNodeSetContext(f1, &leaf1);
  YGNodeStyleSetDisplay(f1, YGDisplayNone);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>

<details><summary>cluster nonfinite both height add (13 seeds), minimal steps 3</summary>

```cpp
// cluster nonfinite both height add (13 seeds), minimal steps 3
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster8) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetJustifyContent(n1, YGJustifySpaceAround);
  YGNodeStyleSetMinHeight(n1, 88.0F);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n2 = YGNodeNewWithConfig(config);
  YGNodeInsertChild(n0, n2, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeRef n3 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(n3, YGDisplayNone);
  YGNodeInsertChild(n1, n3, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetJustifyContent(f1, YGJustifySpaceAround);
  YGNodeStyleSetMinHeight(f1, 88.0F);
  YGNodeRef f2 = YGNodeNewWithConfig(freshConfig);
  YGNodeRef f3 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDisplay(f3, YGDisplayNone);
  YGNodeInsertChild(f0, f2, 0);
  YGNodeInsertChild(f0, f1, 1);
  YGNodeInsertChild(f1, f3, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
  nacar::oracle::expectSameLayout(n2, f2, "node 2");
  nacar::oracle::expectFiniteLayout(n2, "live node 2");
  nacar::oracle::expectFiniteLayout(f2, "fresh node 2");
  nacar::oracle::expectSameLayout(n3, f3, "node 3");
  nacar::oracle::expectFiniteLayout(n3, "live node 3");
  nacar::oracle::expectFiniteLayout(f3, "fresh node 3");
}
```

</details>

<details><summary>cluster nonfinite both left restyle:FlexWrap (12 seeds), minimal steps 2</summary>

```cpp
// cluster nonfinite both left restyle:FlexWrap (12 seeds), minimal steps 2
#include <gtest/gtest.h>
#include <yoga/Yoga.h>

#include "nacar/oracle/src/Expect.h"

TEST(HistoryOracleReproduction, nonfiniteCluster9) {
  YGConfigRef config = YGConfigNew();
  YGConfigSetPointScaleFactor(config, 1.0F);
  YGNodeRef n0 = YGNodeNewWithConfig(config);
  YGNodeRef n1 = YGNodeNewWithConfig(config);
  YGNodeStyleSetDisplay(n1, YGDisplayNone);
  YGNodeInsertChild(n0, n1, 0);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);
  YGNodeStyleSetFlexWrap(n0, YGWrapWrapReverse);
  YGNodeCalculateLayout(n0, YGUndefined, YGUndefined, YGDirectionLTR);

  // Fresh tree built from the final state, with no edit history.
  YGConfigRef freshConfig = YGConfigNew();
  YGConfigSetPointScaleFactor(freshConfig, 1.0F);
  YGNodeRef f0 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetFlexWrap(f0, YGWrapWrapReverse);
  YGNodeRef f1 = YGNodeNewWithConfig(freshConfig);
  YGNodeStyleSetDisplay(f1, YGDisplayNone);
  YGNodeInsertChild(f0, f1, 0);
  YGNodeCalculateLayout(f0, YGUndefined, YGUndefined, YGDirectionLTR);

  nacar::oracle::expectSameLayout(n0, f0, "node 0");
  nacar::oracle::expectFiniteLayout(n0, "live node 0");
  nacar::oracle::expectFiniteLayout(f0, "fresh node 0");
  nacar::oracle::expectSameLayout(n1, f1, "node 1");
  nacar::oracle::expectFiniteLayout(n1, "live node 1");
  nacar::oracle::expectFiniteLayout(f1, "fresh node 1");
}
```

</details>
