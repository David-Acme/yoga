# nacar performance plan for the Yoga fork

Measured at `fbcd93eb` (upstream `b38f9324` plus `NACAR.md`). Nothing under
`yoga/` changed. The measurements and their tools are in `nacar/bench/`:

- `Scenarios.cpp`: one process per scenario, with cachegrind client requests
  around the counted region (the tree build is not counted), and a counting
  `operator new`.
- `run_scenarios.py`: runs the matrix (`scenarios`) and the upstream captures
  (`captures`), and prints the tables below.

Reproduce (GCC 16 and Clang 23, release):

```text
cmake -B build/gcc-release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DNACAR_BENCH=ON
cmake --build build/gcc-release --target nacar-bench
python3 nacar/bench/run_scenarios.py scenarios \
  --bench build/gcc-release/nacar/bench/nacar-bench \
  --valgrind <pinned valgrind>/bin/valgrind --repeat 3 --out build/cg/gcc
```

Counts are instructions (`I refs` of cachegrind with `--cache-sim=no`). Every
scenario was run three times per compiler and gave the same count, the same
allocation count and the same layout hash each time.

Captures use callgrind with `--toggle-collect=YGNodeCalculateLayout`, as in
`benchmark/compare_instructions.py`. The pinned Valgrind here has no
`--toggle-collect` for cachegrind.

## Instruction gate on pull requests

The `bench` job in `.github/workflows/nacar-ci.yml` builds `nacar-bench` for the
head and for the pull request's base commit, with the same flags, and runs both
through the scenario matrix. The head runs twice and must give the same counts
both times. Then:

```text
python3 nacar/bench/run_scenarios.py compare \
  --base <base scenarios dir> --head <head scenarios dir> --margin-percent 0.1
```

A scenario fails if its head instructions are above the base by more than 0.1 %,
or if its region or build allocation count rises at all. Improvements are
printed and do not fail. The table is written to the job summary and uploaded as
`bench-compare`. A base without `nacar/bench` skips the comparison, with a
notice. Pushes run only the determinism check.

## Scenario baseline (10 000 nodes unless noted)

Shape `flat` is one container with N-1 fixed-height leaves. `nested` is a
balanced tree, fan-out 8, alternating columns and rows. `text` is `nested` with
every leaf a text leaf with a measure function. Relayouts start from a laid-out
tree. "leaf-size" changes the height of the middle leaf, "leaf-style" moves it
with a relative `position` (no size change), "root-resize" lays the root out
at 864 instead of 1080.

Full matrix, GCC 16.2 and Clang 23.1, all deterministic over 3 runs. "Allocs"
and "Measure calls" are counted in the region and are the same for both
compilers except where noted.

| Shape  | Nodes | Operation   |      GCC 16 |    Clang 23 | Region allocs | Region bytes | Measure calls |
| ------ | ----: | ----------- | ----------: | ----------: | ------------: | -----------: | ------------: |
| flat   |   200 | full        |     688,474 |     860,477 |             1 |        1,592 |             0 |
| flat   |   200 | leaf-size   |     527,766 |     667,443 |             1 |        1,592 |             0 |
| flat   |   200 | leaf-style  |     527,879 |     667,548 |             1 |        1,592 |             0 |
| flat   |   200 | no-change   |         930 |       1,060 |             0 |            0 |             0 |
| flat   |   200 | root-resize |     692,280 |     863,847 |             1 |        1,592 |             0 |
| flat   |  2000 | full        |   6,885,451 |   8,605,104 |             1 |       15,992 |             0 |
| flat   |  2000 | leaf-size   |   5,268,543 |   6,667,870 |             1 |       15,992 |             0 |
| flat   |  2000 | leaf-style  |   5,268,656 |   6,667,975 |             1 |       15,992 |             0 |
| flat   |  2000 | no-change   |         930 |       1,060 |             0 |            0 |             0 |
| flat   |  2000 | root-resize |   6,930,657 |   8,651,674 |             1 |       15,992 |             0 |
| flat   | 10000 | full        |  34,428,020 |  43,026,118 |             1 |       79,992 |             0 |
| flat   | 10000 | leaf-size   |  26,338,828 |  33,336,600 |             1 |       79,992 |             0 |
| flat   | 10000 | leaf-style  |  26,338,941 |  33,336,705 |             1 |       79,992 |             0 |
| flat   | 10000 | no-change   |         930 |       1,060 |             0 |            0 |             0 |
| flat   | 10000 | root-resize |  34,656,942 |  43,264,404 |             1 |       79,992 |             0 |
| nested |   200 | full        |   1,201,400 |   1,395,936 |            92 |        5,848 |             0 |
| nested |   200 | leaf-size   |     435,323 |     492,917 |            28 |        1,792 |             0 |
| nested |   200 | leaf-style  |     317,342 |     355,340 |            18 |        1,152 |             0 |
| nested |   200 | no-change   |         985 |       1,108 |             0 |            0 |             0 |
| nested |   200 | root-resize |     930,175 |   1,077,624 |            71 |        4,512 |             0 |
| nested |  2000 | full        |  17,912,313 |  21,123,220 |         1,582 |      101,192 |             0 |
| nested |  2000 | leaf-size   |   2,603,837 |   2,894,747 |           178 |       11,392 |             0 |
| nested |  2000 | leaf-style  |   1,002,686 |     987,097 |            21 |        1,344 |             0 |
| nested |  2000 | no-change   |         985 |       1,108 |             0 |            0 |             0 |
| nested |  2000 | root-resize |   9,739,406 |  11,394,854 |           973 |       62,240 |             0 |
| nested | 10000 | full        | 123,598,986 | 145,666,238 |        11,739 |      751,208 |             0 |
| nested | 10000 | leaf-size   |  20,467,339 |  23,354,605 |         1,895 |      121,280 |             0 |
| nested | 10000 | leaf-style  |   5,089,705 |   5,018,800 |           120 |        7,680 |             0 |
| nested | 10000 | no-change   |         985 |       1,108 |             0 |            0 |             0 |
| nested | 10000 | root-resize |  54,512,001 |  63,904,609 |         5,928 |      379,336 |             0 |
| text   |   200 | full        |   2,654,059 |   3,048,073 |           130 |        8,272 |           382 |
| text   |   200 | leaf-size   |     514,610 |     590,701 |            30 |        1,920 |             8 |
| text   |   200 | leaf-style  |     227,924 |     257,350 |            14 |          896 |             2 |
| text   |   200 | no-change   |         985 |       1,108 |             0 |            0 |             0 |
| text   |   200 | root-resize |   1,807,850 |   2,109,474 |           124 |        7,904 |            40 |
| text   |  2000 | full        |  45,524,837 |  53,102,456 |         3,965 |      253,592 |         4,874 |
| text   |  2000 | leaf-size   |   4,614,313 |   5,310,725 |           446 |       28,544 |            10 |
| text   |  2000 | leaf-style  |     851,313 |     895,227 |            43 |        2,752 |             3 |
| text   |  2000 | no-change   |         985 |       1,108 |             0 |            0 |             0 |
| text   |  2000 | root-resize |  44,689,745 |  52,479,466 |         4,567 |      292,120 |           743 |
| text   | 10000 | full        | 240,888,494 | 280,261,793 |        17,368 |    1,111,480 |        20,266 |
| text   | 10000 | leaf-size   |  27,796,313 |  32,141,062 |         1,788 |      114,432 |             8 |
| text   | 10000 | leaf-style  |   4,093,760 |   4,274,639 |           115 |        7,360 |             1 |
| text   | 10000 | no-change   |         985 |       1,108 |             0 |            0 |             0 |
| text   | 10000 | root-resize | 223,568,625 | 262,439,721 |        20,623 |    1,319,808 |         1,826 |

The Clang build has more instructions than GCC in most rows: about 15 % to
25 % on the full layouts and on the flat relayouts. Two leaf-style rows are
slightly lower with Clang (nested 2000 and 10 000), and two are higher (text
leaf-style, 4 % to 5 %). Allocation and measure-call counts are identical for
both compilers.

Upstream captures, callgrind, `YGNodeCalculateLayout` only, no measure delay.
"Relayout" is the count with `--relayout` minus the first layout, as in
`compare_instructions.py`.

| Capture              | Errata      | GCC 16 first layout | GCC 16 relayouts | Clang 23 first layout | Clang 23 relayouts |
| -------------------- | ----------- | ------------------: | ---------------: | --------------------: | -----------------: |
| chat-mac             | as captured |          38,219,851 |       46,715,566 |            44,195,673 |         53,630,944 |
| chat-mac             | none        |          44,199,513 |       54,727,371 |            51,520,983 |         63,246,596 |
| feed-android         | as captured |           7,404,392 |        1,057,931 |             8,576,707 |          1,078,116 |
| feed-android         | none        |           7,933,752 |        1,107,608 |             9,147,961 |          1,132,290 |
| grid-dashboard       | as captured |             323,974 |          333,437 |               300,529 |            310,426 |
| grid-dashboard       | none        |             325,818 |          334,901 |               304,332 |            313,256 |
| grid-gallery         | as captured |              88,741 |          186,577 |                82,552 |            167,691 |
| grid-gallery         | none        |              88,935 |          187,023 |                82,825 |            168,313 |
| profile-ios          | as captured |           1,482,532 |        1,053,726 |             1,747,296 |          1,220,816 |
| profile-ios          | none        |           1,392,976 |        1,549,929 |             1,639,148 |          1,805,111 |
| rendering-sample-mac | as captured |             689,016 |        1,228,844 |               788,568 |          1,391,022 |
| rendering-sample-mac | none        |             802,414 |        1,416,004 |               930,053 |          1,613,743 |

The relayout column is the relayouts after the first layout (no change, one
measured node dirty if the capture has one, 80 % width, full width again), as
in `compare_instructions.py`: the run with relayouts minus the run without.
Every row was run three times per compiler. The counts were identical in all
three runs, for all 12 rows and both compilers.

## Where the instructions go

Self instruction counts from `cg_annotate`, grouped by function name. The
cache check and the rounding are partly inlined into their callers, so their
shares are lower bounds. The first-layout code is in the region for `full`.

| Scenario (GCC)           |    Total | Cache lookups | Whole-tree rounding | HasNewLayout and event publish | Measure path |
| ------------------------ | -------: | ------------: | ------------------: | -----------------------------: | -----------: |
| flat 10000 full          |  34.43 M |       inlined |       3.95 M (11 %) |                   0.30 M (1 %) | 1.36 M (4 %) |
| flat 10000 leaf-size     |  26.34 M |  1.80 M (7 %) |       3.95 M (15 %) |                   0.30 M (1 %) |           ~0 |
| flat 10000 root-resize   |  34.66 M |       inlined |       3.95 M (11 %) |                   0.30 M (1 %) | 1.36 M (4 %) |
| nested 10000 full        | 123.60 M |  1.89 M (2 %) |        3.95 M (3 %) |                   1.22 M (1 %) | 1.50 M (1 %) |
| nested 10000 leaf-size   |  20.47 M |  0.39 M (2 %) |       3.95 M (19 %) |                   0.17 M (1 %) |       0.03 M |
| nested 10000 leaf-style  |   5.09 M |        0.03 M |       3.95 M (78 %) |                         0.01 M |           ~0 |
| nested 10000 root-resize |  54.51 M |  1.05 M (2 %) |        3.95 M (7 %) |                   0.51 M (1 %) |       0.08 M |
| text 10000 full          | 240.89 M | 17.70 M (7 %) |        3.40 M (1 %) |                   2.79 M (1 %) | 5.34 M (2 %) |
| text 10000 leaf-size     |  27.80 M |  2.25 M (8 %) |        2.50 M (9 %) |                   0.25 M (1 %) |       0.02 M |
| text 10000 leaf-style    |   4.09 M |  0.14 M (3 %) |       2.50 M (61 %) |                         0.02 M |           ~0 |

Hottest functions, GCC, 10 000 nodes:

- **flat leaf-size, 26.3 M**: `calculateLayoutInternal` 2.28 M, `calculateLayoutImpl`
  2.20 M, `distributeFreeSpaceSecondPass` 2.17 M, `roundValueToPixelGridDouble`
  2.16 M, `isCachedForOwnerSize` 1.80 M, `computeMarginForAxis` 1.58 M,
  `roundLayoutResults<true>` 1.49 M, `Node::setPosition` 1.37 M,
  `computeFlexBasisForChildren` 1.27 M, `calculateFlexLine` 1.10 M. The
  relayout visits all 9 998 children with a cache hit, so each child pays for
  the flex loop again.
- **nested leaf-style, 5.09 M**: `roundValueToPixelGridDouble` 2.16 M and
  `roundLayoutResults<true>` 1.49 M are 78 % of the relayout. Only 126 nodes are
  laid out (`layout` 30, `cached_layout` 96). For the other 9 874 nodes the
  only remaining work is the rounding walk.
- **nested full, 123.6 M**: `calculateLayoutImpl` 20.4 M, `distributeFreeSpaceSecondPass`
  13.5 M, `computeFlexBasisForChildren` 13.4 M, `calculateLayoutInternal` 10.9 M,
  `StyleValuePool::getSize` 6.7 M, `calculateFlexLine` 6.2 M, `processDimensions` 5.2 M.
- **text full, 240.9 M**: `computeMarginForAxis` 27.9 M and `resolveLength` 26.5 M
  (22 % together; every text leaf has a 2-unit margin), `calculateLayoutInternal`
  24.2 M, `calculateLayoutImpl` 23.8 M, `computeFlexBasisForChildren` 20.4 M,
  the cache checks 17.7 M, the measure path 5.3 M.

Layout visits, from the `--stats` mode (one pass each):

| Scenario                 | Performed layouts (`layout` + `cached_layout`) | Measures (`measure` + `cached_measure`) |
| ------------------------ | ---------------------------------------------: | --------------------------------------: |
| flat 10000 leaf-size     |                                      2 + 9 998 |                               1 + 9 998 |
| nested 10000 full        |                                 11 108 + 2 879 |                         20 593 + 46 808 |
| nested 10000 leaf-size   |                                       36 + 124 |                           1 889 + 9 583 |
| nested 10000 leaf-style  |                                        30 + 96 |                               102 + 562 |
| nested 10000 root-resize |                                         9 + 64 |                          5 815 + 28 057 |

Only performed layouts write the rounded fields (`dimensions_`, the position)
and set `hasNewLayout`. Measures write only the measured size. This is why the
rounding pass is the cost that does not follow the change.

## Memory

From `build/scratch/layout.cpp` (offsetof, no `pahole` installed), GCC 16,
x86-64, LP64. Offsets are from the start of the struct.

`Node`, 688 bytes:

| Member                                                                                                              | Offset |              Size |
| ------------------------------------------------------------------------------------------------------------------- | -----: | ----------------: |
| bit fields `hasNewLayout_`, `isReferenceBaseline_`, `isDirty_`, `alwaysFormsContainingBlock_`, `nodeType_` (5 bits) |      0 | 1 used, 7 padding |
| `context_`                                                                                                          |      8 |                 8 |
| `measureFunc_`                                                                                                      |     16 |                 8 |
| `minContentMeasureFunc_`                                                                                            |     24 |                 8 |
| `minContentWidth_`, `minContentHeight_`                                                                             | 32, 36 |              4, 4 |
| `baselineFunc_`, `dirtiedFunc_`                                                                                     | 40, 48 |              8, 8 |
| `style_` (`Style`)                                                                                                  |     56 |               160 |
| `layout_` (`LayoutResults`)                                                                                         |    216 |               396 |
| padding                                                                                                             |    612 |                 4 |
| `lineIndex_`                                                                                                        |    616 |                 8 |
| `contentsChildrenCount_`                                                                                            |    624 |                 8 |
| `owner_`                                                                                                            |    632 |                 8 |
| `children_`                                                                                                         |    640 |                24 |
| `config_`                                                                                                           |    664 |                 8 |
| `processedDimensions_`                                                                                              |    672 |                16 |

`LayoutResults`, 396 bytes:

| Member                                                                        |             Offset |          Size |
| ----------------------------------------------------------------------------- | -----------------: | ------------: |
| `computedFlexBasisGeneration`, `computedFlexBasis`, `computedAutoMinMainSize` |            0, 4, 8 |       4, 4, 4 |
| `minContentGeneration`, `minContentOwnerWidth`, `minContent`                  |         12, 20, 28 |       8, 8, 8 |
| `generationCount`, `configVersion`                                            |             36, 40 |          4, 4 |
| `lastOwnerDirection`                                                          |                 44 | 1 (3 padding) |
| `nextCachedMeasurementsIndex`                                                 |                 48 |             4 |
| `cachedMeasurements[8]`                                                       |                 52 |           224 |
| `cachedLayout`                                                                |                276 |            28 |
| bit fields (`direction_`, `hadOverflow_`, two flags, `flexFreeze_`)           |                304 | 1 (3 padding) |
| `dimensions_`, `measuredDimensions_`, `rawDimensions_`                        |      308, 316, 324 |       8, 8, 8 |
| `position_`, `margin_`, `border_`, `padding_`                                 | 332, 348, 364, 380 |       16 each |

`CachedMeasurement`, 28 bytes: six floats (0 to 23), `widthSizingMode` 24,
`heightSizingMode` 25, `hasDefiniteHeight` 26, one byte of padding at 27.

`Style`, 160 bytes: a 6-byte bit-field block at 0 (42 of 48 bits used), then
`flex_` 6, `flexGrow_` 8, `flexShrink_` 10, `flexBasis_` 12, `margin_` 14 (9 edges,
18 bytes), `position_` 32, `padding_` 50, `border_` 68, `gap_` 86 (6), `dimensions_` 92,
`minDimensions_` 96, `maxDimensions_` 100, `aspectRatio_` 104, 2 bytes padding,
`order_` 108, `grid_` 112 (8, pointer), `pool_` 120 (40 bytes:
`SmallValueBuffer<4>` with `count_`, 16 bytes of inline values, a `bitset<4>`
of 8 bytes and an overflow pointer).

Padding per node: `Node` 11, `LayoutResults` 6 plus the bit byte, `Style` 2,
nine `CachedMeasurement` tails 9, pool 6. That is about 34 bytes, 5 % of a
node.

Per 10 000 nodes: `Node` 6.88 MB (dhat: 6 880 000 bytes from
`YGNodeNewWithConfig`). Of each node, 252 bytes are measurement caches
(224 + 28), 2.52 MB in total.

Measurement cache use, counted per node after a full layout:

- flat: `nextCachedMeasurementsIndex` is 1 for 9 999 nodes. One of 8 entries used.
- nested: 0:1, 1:8 078, 2:680, 3:665, 4:64, 7:512. Average 1.53 entries.
- text: 0:666, 1:665, 2:8 093, 4:64, 7:512. Average 2.07 entries.

Allocations (GCC and Clang agree on counts):

- Build: `YGNodeNew` is one 688-byte allocation per node. Child vectors add
  0.5 allocations per node in the nested tree (15 001 total at 10 000 nodes).
- Layout: all region allocations come from `calculateFlexLine`, which calls
  `itemsInFlow.reserve(node->getChildCount())` for every line of every flex
  container. dhat attributes all 11 739 region allocations of nested full to
  that line, and none to anything else. The flat tree makes one allocation of
  80 KB per layout (10 000 pointers). A wrapped container with L lines reserves
  L times its child count, so the transient bytes grow with lines times children.
- Count of region allocations per node: 1.17 for nested full, 0.19 for nested
  leaf-size, 0 for no-change. nacar's budget is 0 per frame.

## Upstream history (already in the baseline)

| Commit     | PR    | What it did                                                     |
| ---------- | ----- | --------------------------------------------------------------- |
| `85732fdc` | #2201 | one tag check and one value load for point and percent handles  |
| `6096d623` | #2204 | reuse resolved sizes and edges in flex layout                   |
| `f12b7439` | #2208 | the five config getters that layout reads are inline            |
| `9ea0a9c9` | #2218 | bits for "any padding, border or position set" in `Style`       |
| `a0655f89` | #2219 | fewer style lookups in min-content walks                        |
| `5114b13d` | #2223 | skip resolving unset axis bounds                                |
| `77519869` | #2225 | benchmark CI: measure calls, relayout hashes, cache-miss tables |

Also in the history and relevant here: `3d8917a0` (#2216, round only the root
when its layout is answered from the cache), `8baa793f` (#2227), `0d960153`
(#2226). The upstream benchmark CI reports relayout instructions only as the
difference from the first layout, which is the same method as the table above.

## Ranked plan

Gains are instruction counts from the baseline tables unless marked "bytes".
"Est." means computed from profile shares, not measured. Each change keeps
every `YG*` function and its results bit for bit; the C API is unchanged in
all ten.

|   # | Idea                                                                                                                                                                                                                     | Expected gain                                                                                                                                                                                                                                                                                                              | Risk to correctness                                                                                                                                                                               | C API                                | Differential check                                                                                                         |
| --: | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------ | -------------------------------------------------------------------------------------------------------------------------- |
|   1 | Re-round only the nodes this pass performed (track performed layouts and absolute origin changes)                                                                                                                        | Nested leaf-style 5.09 M to about 1.1 M (-78 %). Nested leaf-size 20.5 M to about 16.6 M (-19 %). Text leaf-size -9 %. Est. nested root-resize -6 % (the rounded values of the 73 performed nodes and of any subtree whose origin moved must still be redone). Flat and full: 0 (the flat relayout performs all children). | Medium. A node's rounded values depend on its absolute origin, so a moved ancestor must re-round its subtree. Measure-only visits must not be skipped if they write rounded fields (they do not). | Yes                                  | Layout hash after each mutation against a fresh tree (history oracle), plus sibling-resize cases that move later siblings. |
|   2 | Skip clean in-flow children of a dirty container: memoize each child's resolved flex inputs (basis, margins, bounds) by generation, and skip the cache-hit visit when the child's cache entry and position are unchanged | Est. flat leaf-size 26.3 M to 14-17 M (-35 to -45 %). Flex-input and margin work is about 7.0 M and visit work about 5.5 M of the 26.3 M.                                                                                                                                                                                  | High. Summation order must stay the same to keep bits identical; floats make reordering a result change.                                                                                          | Yes                                  | Flat-row differential fuzz with mutations, plus the measure-call count (must not change).                                  |
|   3 | No allocation in `calculateFlexLine`: use a reusable per-pass buffer, or a span over the ordered children when the line is the whole container                                                                           | Region allocations 11 739 to 0 (nested full), 1 895 to 0 (leaf-size), 1 to 0 (flat). Transient bytes 751 KB to 0 (nested), 80 KB to 0 (flat). Instructions -0.4 to -1 % (malloc share 0.49 M, plus free). Meets nacar's zero-allocation budget.                                                                            | Low                                                                                                                                                                                               | Yes                                  | Layout hash, and the counting allocator in `nacar-bench` (region allocations must be 0).                                   |
|   4 | Measurement cache: keep 2 entries inline and move entries 3 to 8 to an overflow block, allocated with the node                                                                                                           | Bytes: -168 per node (`LayoutResults` 396 to 228). Only 12 % (nested) and 6 % (text) of nodes need the overflow block. 10 000 nested nodes: 6.88 MB to 5.20 MB, or 5.48 MB with the overflow blocks (-20 %). Instructions about 0.                                                                                         | Medium. The eviction order (ring of 8) must stay identical, or results and measure calls change. The overflow block must come from the build path to keep 0 allocations per frame.                | Yes                                  | Layout hash and region measure calls across all 45 scenarios unchanged.                                                    |
|   5 | Resolved margins: compute `computeMarginForAxis` and its physical pieces once per node per owner width in a pass                                                                                                         | Text full: margins are 60.7 M of 240.9 M. Est. -15 to -17 % for text full. Flat leaf-size: 3.4 M of 26.3 M, est. -5 to -8 %.                                                                                                                                                                                               | Low. Key the memo by owner width and direction.                                                                                                                                                   | Yes                                  | Layout hash across all scenarios.                                                                                          |
|   6 | Cache check fast path: inline `isCachedForOwnerSize`, skip the owner comparisons when the style does not resolve against the owner, and skip `isCompatibleSize` rounding when the sizes are equal                        | Flat leaf-size 1.80 M of 26.3 M, est. -4 to -5 %. Text full cache checks 24.4 M of 240.9 M, est. -5 to -8 %.                                                                                                                                                                                                               | Low (code motion)                                                                                                                                                                                 | Yes                                  | Layout hash and measure calls.                                                                                             |
|   7 | Move cold callbacks (`measureFunc_`, `minContentMeasureFunc_`, `baselineFunc_`, `dirtiedFunc_`, `context_`) and the min-content memo to a side table allocated only when set                                             | Bytes: -32 per node for nodes without callbacks (all of flat and nested), so -0.32 MB per 10 000 nodes. The memo (24 bytes) and `computedAutoMinMainSize` (4 bytes) go too, when unused.                                                                                                                                   | Low                                                                                                                                                                                               | Yes (the setters keep their meaning) | Layout hash, and a test that setting and clearing a callback keeps results.                                                |
|   8 | Pack fields: `lineIndex_` and `contentsChildrenCount_` to 32 bits, bit fields next to the floats, `LayoutResults` field order, `SmallValueBuffer` flag byte                                                              | Bytes: `Node` 688 to 680, `LayoutResults` 396 to 392, `Style` 160 to 152 (SmallValueBuffer 40 to 32). -20 per node, -3 %.                                                                                                                                                                                                  | Low                                                                                                                                                                                               | Yes (internal types)                 | `static_assert` on sizes; layout hash.                                                                                     |
|   9 | Inline the "no subscriber" test in `Event::publish`, and keep `hasNewLayout` a plain store                                                                                                                               | Est. -1 % (`Event::publish` 0.30 M of flat leaf-size; 1.2 M of nested full).                                                                                                                                                                                                                                               | None                                                                                                                                                                                              | Yes (events unchanged)               | Layout hash.                                                                                                               |
|  10 | Fewer branches in `roundValueToPixelGridDouble`: the six calls per node each go through the same classification chain; a restructured form of the same double arithmetic                                                 | Est. -1 M per rounding pass at 10 000 nodes (-25 % of 3.95 M, guessed from the branch count, not measured). Also helps item 1.                                                                                                                                                                                             | Low if the double operations stay exactly as they are                                                                                                                                             | Yes                                  | Layout hash, plus NaN, infinity and -0 inputs.                                                                             |

Not in the top ten, and not recommended as they stand:

- **Float instead of double in the rounding.** The rounding is about 395
  instructions per node. A float version would be cheaper, but results would
  change bits, which breaks the C API's results and the determinism goal.
- **Eight measurement entries down to four.** Saves 112 bytes per node, but which
  entries survive changes results when the layout depends on its history. Only
  with the oracle proving the results and measure counts unchanged.
- **Incremental sums for the flat loop.** Changes the float summation order, so
  results change. Item 2 keeps the order and removes the per-child work instead.

## Not verified here

- The estimates in items 2, 5, 6, 9 and 10 come from profile shares, not from
  an implementation. They are for ranking only.
- Captures: see the table above. Relayouts on the captures use callgrind's
  toggle, which counts every `YGNodeCalculateLayout` call in the run, so their
  relayout numbers are the same definition as upstream's.
- Clang captures: see the table above.
- Cache misses and branch mispredictions were not simulated here: the scenario
  runs use `--cache-sim=no`, as asked. The upstream CI numbers include them.
- Floating-point results across GCC and Clang were not compared: the layout
  hashes were the same within each compiler only.
- No C++ change to `yoga/` was made. The upstream suite, built with the bench
  option on, gives 1671 tests passed and 1 skipped with GCC 16 and with Clang 23,
  the same as the baseline (`ctest --test-dir build/<dir>/tests -j 2`).
