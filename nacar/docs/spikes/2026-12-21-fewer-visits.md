# Why a node is visited so often, and what other engines do

> **Dated study.** Date: 2026-12-21. Base commit: `edf72b66`.
>
> **Still valid:** all of it. The two prototypes were built again
> independently, and the cycles measured then are in the
> [plan](../plans/2026-12-21-layout-core-refactor.md#what-the-study-found).
>
> **Overtaken:** nothing yet.

Our code: `integrate` at `edf72b66`; paths without a repository are under `yoga/`. Prototypes ran in a scratch copy; no worktree was changed. "Measured" means I ran it, "source" means I read it in the linked code, "inference" is my reading.

## 1. Summary

**Main result.** The high visit count does not come from a cache that is too small. Containers are asked the same question under different keys. A small change to the lookup removes most of it, so a rewrite of the core is not justified yet.

| Question                    | Answer                                                                                                                                                                                                                                                              | Confidence                                           |
| --------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------- |
| 1. Why 14.5 visits?         | Each container asks a child for its basis, its cross size and its stretched layout. Each ancestor's height also reaches the child as a new height limit, which makes a new key. One container was measured 7 times at the same width and gave 1056 x 806 every time | High (measured)                                      |
| 2. How do others avoid it?  | Blink checks whether an old result still gives the right size, not only whether the inputs are equal. Servo and Blink record whether a result depends on height. Gecko skips the final pass if the measured size is already final. Taffy uses exact keys only       | High (source); depth cost of the others not measured |
| 3. Which cache is exact?    | Exact keys on every input the result reads, plus a recorded "depends on height" bit. Fixed point is not needed for live to equal fresh                                                                                                                              | High on the principle, medium on full coverage       |
| 4. Relayout after one leaf? | They mark ancestors up to a boundary and reuse clean siblings. For us, once prototype A is in, 80 to 87% of a one-leaf relayout in the nested and text trees is pixel rounding of the whole tree                                                                    | High (measured)                                      |
| 5. Parallel layout?         | Not now. Published results go from 3.2x faster to 0.74x on 4 threads, and it needs a stricter measure callback                                                                                                                                                      | Medium                                               |

### Recommended work, in order

|     | Design                                                                                                | Gain (10,000 nodes)                                                                                                                                                             | Size of the work                                                                                                                       | Risk                                                   | Smallest prototype                                                                                 |
| --- | ----------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------ | -------------------------------------------------------------------------------------------------- |
| A   | Containers reuse a measurement that already answers the question, unless the result depends on height | Measured: text full -54%, nested full -57%, one leaf -76 to -89%, root resize -70 to -89%. Text visits 14.5 to 6.5 per node. Flat: none, and flat root resize +10.6% as written | Small to medium: about 100 to 200 lines plus tests in `CalculateLayout.cpp`, `Cache.*`, `CachedMeasurement.h`, `LayoutResults.h`, grid | Medium: a missed dependency gives a wrong size         | Done (section 3). Next: replace the scratch tree walk with a recorded bit                          |
| B   | Lay a stretched child out once when its cross size is already known                                   | Measured: flat full -10.8%. About neutral on text full on top of A. Alone, root resize is about 4 to 5% worse on text and nested                                                | Very small: about 5 lines in `distributeFreeSpaceSecondPass`, plus tests                                                               | Low                                                    | Done (section 3). Next: measure root resize on top of the real A                                   |
| C   | Round only the subtrees that changed or moved                                                         | Upper limit after A: one-leaf relayout 80 to 87% cheaper again                                                                                                                  | Medium: about 100 to 200 lines in `PixelGrid.cpp`, `LayoutResults.h`, `Node.*`                                                         | Medium: a moved ancestor changes the rounding below it | Skip a clean subtree whose absolute origin and unrounded size are bit-equal; compare layout hashes |
| D   | Skip clean children inside a dirty flex container, using sizes stored per item                        | Flat one-leaf relayout: perhaps -20 to -40%, estimate only                                                                                                                      | Large: about 400 to 800 lines across `FlexLine.*`, `FlexBasis.h`, `CalculateLayout.cpp`                                                | High: summation order must stay the same               | One case only: no-wrap column, exact width. Stop if the gain is under 20%                          |
| E   | Fixed-point units                                                                                     | No speed gain shown                                                                                                                                                             | Very large: about 12,600 lines of algorithm, node and grid code use floats                                                             | High: results change                                   | Do not start. First count the Chromium mismatches that sub-pixel units would explain               |
| F   | Parallel layout                                                                                       | Unknown                                                                                                                                                                         | Large, plus a new callback contract                                                                                                    | High                                                   | Do not start                                                                                       |

**Recommendation.** Do A, then B, then C, and measure again. Consider D only if flat relayout still matters. Leave E and F out. A pending branch, `cache-gaps`, already makes the leaf rule exact.

**Open point on A.** With the guard, all 480 determinism trees match the base. The oracle still shows 3 more flex and 16 more grid mismatch steps out of 300,000 (base 14,281 and 14,887). I did not find the cause. Resolve it before merging.

## 2. Question 1: where the visits come from

### 2.1 Steps, from the code

| Step                  | Place                                         | Visit                                 | When                                                                                                                                |
| --------------------- | --------------------------------------------- | ------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------- |
| Flex basis            | `algorithm/FlexBasis.h:701`                   | measure                               | Each in-flow child without a definite main size or usable basis, every time the container is computed                               |
| Automatic minimum     | `CalculateLayout.cpp:657`, `MinContent.h:162` | separate walk, not counted as a visit | Items that grow or shrink, only without the `MinSizeUndefinedInsteadOfAuto` erratum, which is on by default (`config/Config.h:108`) |
| Flexed and cross size | `CalculateLayout.cpp:1102`                    | measure, or layout if not stretched   | Each child of each line; skipped only when measuring with an exact cross size (`:2312`)                                             |
| Stretch               | `CalculateLayout.cpp:2588`                    | layout                                | Each stretched child, layout pass only                                                                                              |
| Multi-line stretch    | `FlexLine.cpp:363`                            | layout                                | Wrapping or baseline containers, if the size differs (`:355`)                                                                       |

A stretched child gets two questions when its parent is measured and three when it is laid out, because `requiresStretchLayout` (`:1072`, `:1098`) turns the second into a measure.

### 2.2 Counts, measured

text-10000 full: 145,513 visits, the same total as the benchmark reports.

| Step                 | Leaf runs | Leaf hits | Container runs | Container hits |
| -------------------- | --------: | --------: | -------------: | -------------: |
| Basis                |    16,835 |    55,053 |          5,356 |          1,995 |
| Flexed or cross size |         0 |    47,181 |          3,820 |          1,842 |
| Stretch              |     3,431 |     5,319 |          1,249 |              0 |
| Multi-line stretch   |         3 |     3,428 |              0 |              0 |

- Measure runs per container at tree levels 2 to 5: 2, 4, 7, 8.
- **Cache size is not the cause.** 32 entries give the same counts as 8, and no exact key is computed twice. With 4 entries, measures rise from 26,011 to 27,341.
- With all errata cleared the pattern is the same (149,609 visits).

### 2.3 One container, all its visits

A row container at level 4. S = StretchFit, M = MaxContent, F = FitContent.

| Asked by         | Width  | Height  | Outcome |
| ---------------- | ------ | ------- | ------- |
| basis            | 1056 F | M       | run     |
| flexed size      | 1056 F | 806 S   | run     |
| basis            | 1056 S | M       | run     |
| basis            | 1056 F | 51766 F | run     |
| flexed size      | 1056 F | 806 S   | hit     |
| basis            | 1056 S | 51766 F | run     |
| basis            | 1056 S | 6462 F  | run     |
| flexed size      | 1056 S | 806 S   | run     |
| stretch (layout) | 1056 S | 806 S   | run     |

Every answer was 1056 x 806. Two causes (inference from this trace and the code):

1. The content height of each ancestor comes down as a `FitContent` height (`FlexBasis.h:588`), so each ancestor can add a key for everything below it.
2. "Exactly the size you just reported" counts as a new question.

Leaves already answer both from an earlier result (`Cache.cpp:48-54`). Containers need equal keys (`CalculateLayout.cpp:2997`).

### 2.4 Growth with depth, measured

A chain of alternating rows and columns with one text leaf:

| Depth | Visits per node, base | Visits per node, prototype A |
| ----: | --------------------: | ---------------------------: |
|     4 |                   5.8 |                          3.8 |
|     8 |                  10.8 |                          4.3 |
|    16 |                  13.7 |                          4.6 |
|    24 |                  14.8 |                          4.8 |

Runs double at first, then keys coincide, so in this chain the cost per node levels off instead of growing exponentially. One percentage height on the leaf removes A's gain for the whole chain (14.7 at depth 24), which is why the bit must stop at an ancestor with a definite height.

## 3. Prototypes, measured

GCC, Release -O2, cachegrind instructions (Ir), 10,000 nodes.

### 3.1 Prototype A

After the exact lookup misses for a container measure, apply the rule leaves use.

| Scenario           |     Base Ir |       A, Ir | Change | Measures run     |
| ------------------ | ----------: | ----------: | -----: | ---------------- |
| text full          | 234,955,867 | 107,767,496 | -54.1% | 26,011 to 18,813 |
| text leaf-size     |  27,042,566 |   3,106,594 | -88.5% | 1,359 to 28      |
| text root-resize   | 217,742,314 |  64,617,403 | -70.3% | 10,999 to 3,136  |
| nested full        | 116,715,342 |  50,010,780 | -57.2% | 20,593 to 11,183 |
| nested leaf-size   |  19,374,232 |   4,571,017 | -76.4% | 1,889 to 29      |
| nested root-resize |  51,108,348 |   5,526,547 | -89.2% | 5,815 to 64      |
| flat full          |  33,790,642 |  33,790,642 |     0% | same             |
| flat leaf-size     |  25,702,220 |  25,772,206 |  +0.3% | same             |
| flat root-resize   |  34,020,334 |  37,619,975 | +10.6% | same             |

- Layout hashes match the base in all nine rows.
- These figures are for the unguarded, tolerant variant. The guarded exact variants run the same number of measures, but their scratch tree walk costs extra (text full 114.6 M), so the final cost with a recorded bit is not measured.
- Whole process, text full: 86.6 M to 46.8 M user cycles (-46%, five runs, busy machine).
- Text callbacks in a full layout stay at 20,266. A leaf is really asked at two widths.
- The flat root-resize loss is the second lookup failing. It should be avoidable by doing both checks in one loop (not tested).

Safety, 10,000 oracle seeds per mode:

| Variant                                                          | Determinism trees changed | Flex mismatch steps | Grid mismatch steps |
| ---------------------------------------------------------------- | ------------------------: | ------------------: | ------------------: |
| Base                                                             |                         - |              14,281 |              14,887 |
| Tolerant compare, no guard                                       |                         2 |              14,346 |              14,927 |
| Exact compare, no guard                                          |                         2 |              14,326 |              14,910 |
| Exact, percentage heights refused                                |                         0 |              14,292 |              14,898 |
| Exact, also refusing wrapping columns, overflow and aspect ratio |                         0 |              14,284 |              14,903 |
| Exact, also refusing grow or shrink below                        |                         0 |              14,284 |              14,900 |

The last row loses the nested gain; the others keep it all.

How to build it: record one bit per result, "depends on the height limit or on height being definite". Set it for a percentage height, minimum, maximum, basis or row gap that resolves against that height, for wrapping columns, and at first for all grids. Combine it from children, also on cache hits. `CachedMeasurement` has two one-byte modes and one flag in a four-byte slot (`node/CachedMeasurement.h:28-34`), so a flag should fit without growing the node.

### 3.2 Prototype B

In `distributeFreeSpaceSecondPass`, a stretched child of a no-wrap container is laid out at once if both its sizes are exact and it has no aspect ratio. The stretch step then hits the layout cache. Blink and Taffy skip the same measure (section 4).

- flat full: 33.37 M to 29.78 M Ir (-10.8%, same compiler flags on both sides). Measures fall from 9,999 to 0.
- Determinism: 0 trees changed. Oracle mismatch steps fall to 14,207 (flex) and 14,819 (grid).
- Alone, root resize gets worse: text +3.7%, nested +5.3%. These two compare slightly different build commands, so allow about 1% of error.

### 3.3 What remains after A

Share of a one-leaf relayout spent in the three rounding functions: nested 86.5%, text 80.3%. `roundLayoutResults<true>` visits the whole tree every time (`algorithm/PixelGrid.cpp:151-157`).

For flat one-leaf relayout no single function dominates: the largest is 8.9%, and rounding is 15.4% in total. The cost is the parent's own loops over 10,000 children. That is why D is a large change with an uncertain gain.

## 4. Question 2: other engines

| Engine, commit, licence                                   | Kept per node                                                                                | Kept per item during flex                                     | Repeated passes                                             | Worst case in depth                                                                    |
| --------------------------------------------------------- | -------------------------------------------------------------------------------------------- | ------------------------------------------------------------- | ----------------------------------------------------------- | -------------------------------------------------------------------------------------- |
| Blink `24617a87`, BSD 3-clause                            | One min/max inline size, plus up to 8 by block size; up to 8 measure results; layout results | Base, hypothetical and flexed size, min/max, margins, factors | Old result reused if it gives the same size                 | Chrome's team describes O(2^n) without caching and O(n) with it                        |
| Taffy `6552ae50`, MIT                                     | 9 measure sizes, 1 layout                                                                    | About 30 fields, including margins, padding and target sizes  | Exact keys only                                             | Not measured. No reuse across different keys, so it may repeat our pattern (inference) |
| Servo `87507535`, MPL-2.0                                 | One intrinsic inline size, one layout result, each with a "depends on block size" flag       | Own flex code                                                 | Laid out again for stretch only if the result depends on it | Not measured                                                                           |
| Gecko `58d2c916`, MPL-2.0                                 | One block-axis measurement and the last final size per flex item                             | `FlexItem`                                                    | Final pass skipped if the measured size is final            | A comment says the cache prevents exponential reflow                                   |
| WebKit `5f203575`, BSD 2 or 3-clause in the files checked | A cached block-axis size per flex item is mentioned                                          | Not studied                                                   | Not studied                                                 | Not confirmed                                                                          |

Evidence:

- **Blink** ([layout directory](https://github.com/chromium/chromium/tree/24617a8745f6ee4e803ae3daf442f9a4a916aaf5/third_party/blink/renderer/core/layout)). Min/max: `min_max_sizes_cache.h:32-87`, `layout_box.h:948-1005`. Measure results, least recently used out first: `measure_cache.h:33`, `measure_cache.cc:13-44`. Reuse by resulting size: `layout_utils.cc:185-307`. It refuses reuse when flex or grid had a fixed block size (`:264-270`), when a percentage block size matters (`:286-292`) or when definiteness changed (`:323-329`). Our A needs the same exclusions. A line with a definite cross size skips the cross pass: `flex/flex_layout_algorithm.cc:1547`. Per-item data: `flex/flex_item.h:98-137`. Complexity: [LayoutNG article](https://developer.chrome.com/docs/chromium/layoutng).
- **Taffy.** [`src/tree/cache.rs`](https://github.com/DioxusLabs/taffy/blob/6552ae5054ca75803adb724dccb2df611c01de94/src/tree/cache.rs): size `:10`, keys as float bits `:36-90`, lookup `:272-299`, second-chance eviction `:340-353`. `src/compute/flexbox.rs`: item `:31-120`, basis `:1186`, automatic minimum `:1228`, cross size skipped when the line size is known `:2012-2025`, final layout `:2634`.
- **Servo.** [`layout_box_base.rs`](https://github.com/servo/servo/blob/875075355c13ed501ee9018ed0ba992d526addb6/components/layout/layout_box_base.rs) `:97-124`, `:445-466`; `flexbox/layout.rs:1218-1228`, `:1596-1606`.
- **Gecko.** [`nsFlexContainerFrame.cpp`](https://github.com/mozilla-firefox/firefox/blob/58d2c916b7bc1944b9cf34f0d74ce909fbe73e65/layout/generic/nsFlexContainerFrame.cpp) `:1859-1945`, `:2683-2790`.
- **WebKit.** `Source/WebCore/layout/formattingContexts/flex/FlexFormattingContext.cpp:877,911`.

An earlier study said otherwise: Servo's flexbox is its own code (`components/layout/flexbox/layout.rs`), not Taffy.

## 5. Question 3: an exact cache

A hit is exact if the key holds every input the result reads, compared bit for bit. A rule that reuses a result across keys also needs a reason why the answer cannot change.

| Design                             | Live equals fresh?                                  | Hits                                      | Verdict                                                                      |
| ---------------------------------- | --------------------------------------------------- | ----------------------------------------- | ---------------------------------------------------------------------------- |
| Today: 1e-4 tolerance              | No                                                  | Good for leaves, poor for containers      | Replace                                                                      |
| Exact float keys                   | Yes, if the key is complete                         | Same misses as today                      | Needed, not enough                                                           |
| Slots by kind of question          | Same as its keys                                    | Avoids eviction, which is not our problem | Not worth it                                                                 |
| Separate intrinsic size cache      | Yes, with a dependency flag                         | Good for row basis and automatic minimum  | We have it for min-content (`LayoutResults.h:44-54`); extend later if needed |
| Exact keys plus dependency bit (A) | Yes in principle; residue in section 3.1 still open | Best measured                             | **Recommended**                                                              |
| Fixed point                        | Only if keys are also complete and exact            | No better by itself                       | Not now                                                                      |

One float risk remains in A: the rule computes `available - margin`, which can round. Refusing a reuse when that subtraction is not exact would close it (not tested).

After A, fewer entries may be enough. An earlier study rejected 4 entries (+26%), but without A. Measure it again: each entry is 28 bytes.

### Fixed point

| Topic            | Finding                                                                                                                                                                                                                                                                                                                                            |
| ---------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Units            | Blink and WebKit: int32 at 1/64 px (`layout_unit.h:66-68`; WebKit `platform/LayoutUnit.h:63-66`). Gecko: int32, 60 per CSS px (`gfx/src/AppUnits.h:11`)                                                                                                                                                                                            |
| Overflow         | Blink saturates and turns NaN into 0 (`layout_unit.h:97-100,125-130`). WebKit saturates (`:442`). Gecko's maximum is 2^30 - 1 (`gfx/src/nsCoord.h`). 1/64 px reaches 33,554,432 px. A [public benchmark](https://github.com/nicoburns/browser-layout-bench/tree/cef57b53bf41d4f6ca42818ee6730e197cf0339a) reports Chrome and WebKit clamping there |
| Percentages      | Blink multiplies in float, then truncates to 1/64 (`platform/geometry/length_functions.cc:65-69`)                                                                                                                                                                                                                                                  |
| Flex rounding    | Each item takes its fraction of the space still left, and the last takes the rest, so the sum is exact (`flex/line_flexer.cc:117-171`)                                                                                                                                                                                                             |
| Fractional scale | See the table below. Blink's layout zoom includes the device scale (`core/page/chrome_client.h:608-611`), so its unit is 1/64 of a device pixel (inference). Gecko rounds app units per device pixel to an integer (`gfx/src/nsDeviceContext.cpp:52-55`)                                                                                           |

If the unit were 1/64 of a CSS pixel, one device pixel would not be a whole number of units (my arithmetic):

| Scale | Units per device pixel | Equal items before edges drift half a device pixel |
| ----: | ---------------------: | -------------------------------------------------: |
|  1.25 |                   51.2 |                                                128 |
|   1.5 |                  42.67 |                                                 64 |
| 2.625 |                  24.38 |                                                 33 |

So if fixed point is ever adopted, the unit must be 1/64 of a device pixel.

It would bring exact sums, no NaN and Blink's sub-pixel truncation. It is not needed for live to equal fresh. Equal bits across compilers are already covered by the determinism program with `-ffp-contract=off`.

**What would decide it:** take the Chromium parity corpus after A and count the mismatches under 1/64 px that remain. If few, drop E.

## 6. Question 4: relayout after one leaf changes

| Engine                           | Marking                                                                                                                                    | Boundary                                                                                                                                                                | Clean siblings                                               |
| -------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------ |
| Blink                            | Walks up, stops at a marked ancestor or a boundary (`layout_object.cc:1678-1756`); intrinsic sizes have their own dirty bit (`:1901-1914`) | Needs a cached result, own formatting context, no escaping descendants (`:1452-1556`). **Flex and grid items are never boundaries** (`:1527-1540`), even with `contain` | Cached result per child                                      |
| Flutter `eca4cad8`, BSD 3-clause | Walks up to the boundary                                                                                                                   | Parent ignores the size, sized by parent, tight constraints, or no parent (`rendering/object.dart:2850`)                                                                | Clean child with equal constraints returns at once (`:2851`) |
| Servo                            | Stops clearing intrinsic sizes where they do not depend on content (`layout_box_base.rs:167-191`)                                          | Absolutely positioned boxes only (`layout_root.rs:14-35`)                                                                                                               | One cached result per box                                    |
| Gecko                            | Walks up to a reflow root (`PresShell.cpp:2739`)                                                                                           | Reflow roots                                                                                                                                                            | Clean item with the same final size is skipped               |
| Taffy                            | Clears caches up to an already empty one (`taffy_tree.rs:959-977`)                                                                         | None found                                                                                                                                                              | Cached layout                                                |
| Ours                             | Walks up to a dirty ancestor (`node/Node.cpp:450-458`)                                                                                     | None                                                                                                                                                                    | Cached layout, but the parent runs all its loops             |

Flutter adds a warning: if a parent has read a child's intrinsic size, a change must reach the parent despite the boundary (`rendering/box.dart:2845-2866`).

Recommendation: no boundaries yet. After A, all layout work outside rounding is at most 20% of a one-leaf relayout in the nested and text trees, so a boundary can save little there. Do C first. If profiles later show deep dirty chains, start with nodes that have fixed width and height, no baseline use and no absolute descendants that escape.

## 7. Question 5: parallel layout

- Servo runs flex lines, items and block children in parallel (`flexbox/layout.rs:1178-1250`, `flow/mod.rs:1150-1160`), only when at least 4 children have 16 or more nodes, with 3 threads by default (`components/config/prefs.rs:624-626`). [The pull request](https://github.com/servo/servo/pull/34132) gives no speed figures.
- [A study of Servo's older engine](https://arxiv.org/pdf/2002.03850), for style and layout together on 4 threads: 3.2x and 2.5x on two sites, but 0.74x and 0.81x on two others.
- [Meyerovich and Bodik, 2010](https://archives.iw3c2.org/www2010/_lmeyerov/projects/pbrowser/pubfiles/playout.pdf): 4x for layout, from a simulation.

A cuts work by half or more on one thread, with less risk. Parallel layout helps mainly large first layouts, not the small relayouts that are common in a UI (inference).

The measure callback would need to be safe on any thread, give the same result for the same input, touch no other node, and allow concurrent calls on different nodes. The current contract in `YGNode.h` does not mention threads. Event subscribers and clone callbacks would need the same rules. This would have to be opt-in to keep the C API compatible.

## 8. Not confirmed

- The cause of the remaining 3 flex and 16 grid oracle steps in A.
- A with a real recorded bit: its cost, its node size, and its effect on grid. The benchmark has no grid scenario.
- The upstream test suite, Clang builds, the extended oracle pass and Chromium parity were not run on the prototypes.
- The gains of C and D. C's figure is an upper limit from the profile; D's is an estimate.
- Depth cost of Blink, Taffy, Servo, Gecko and WebKit: read in source or comments, not measured.
- WebKit's flex cache and relayout boundaries.
- Line counts for the work are estimates.

## Appendix: prototype A lookup

Added in `calculateLayoutInternal`, in the container measure branch, after the exact loop finds nothing. `fits` is evaluated for each axis, and `isCachedForOwnerSize` must also pass. The entry is refused if the subtree has a percentage height.

```cpp
const auto fits = [](SizingMode mode, float available, SizingMode lastMode,
                     float last, float computed, float margin) {
  if (mode == lastMode &&
      (available == last || (std::isnan(available) && std::isnan(last)))) {
    return true;
  }
  const float size = available - margin;
  if (mode == SizingMode::StretchFit) {
    return size == computed;
  }
  return mode == SizingMode::FitContent &&
      (lastMode == SizingMode::MaxContent ||
       (lastMode == SizingMode::FitContent && last > available)) &&
      computed <= size;
};
```

Prototype B changes one condition in `distributeFreeSpaceSecondPass`:

```cpp
const bool isLayoutPass =
    (performLayout &&
     (!requiresStretchLayout ||
      (!isNodeFlexWrap && childCrossSizingMode == SizingMode::StretchFit &&
       childMainSizingMode == SizingMode::StretchFit &&
       !aspectRatio.isDefined()))) ||
    needsLayoutForBaseline;
```
