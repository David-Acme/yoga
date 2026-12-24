# Changes from upstream

Everything merged into `integrate` that makes the fork differ from upstream
`b38f9324`, where it started. Work that is not merged is not listed.
What it all adds up to in speed and results:
[the fork against upstream](spikes/2026-12-23-upstream-report.md).

## Library changes

Nine of them add an [erratum](reference/errata.md): the
[`flex` shorthand under web defaults](#the-flex-shorthand-under-web-defaults),
[sizes an aspect ratio gives](#sizes-that-an-aspect-ratio-gives),
[pixel rounding](#pixel-rounding-from-unrounded-absolute-edges), the
[flex basis](#the-flex-basis-comes-from-the-request),
[auto margins](#auto-margins-in-the-items-direction), the
[static position of a grid's absolute child](#static-position-of-a-grids-absolute-child),
the [reuse of nearby sizes](#reuse-of-nearby-sizes),
[`order` on grid items](#order-on-grid-items) and
[a minimum above the maximum](#a-minimum-above-the-maximum).

### Dirty flags under `display: none`

- **Wrong:** zeroing a hidden subtree left its nodes dirty, and a zeroed subtree
  was skipped even with a dirty node inside. A node restyled there stayed dirty
  while its ancestor was clean. Later changes did not reach the root, and a child
  inserted there could end up with a NaN size.
- **Changed:** zeroing clears the flag of every node it visits, and never skips a
  dirty node (`yoga/algorithm/CalculateLayout.cpp`).
- **Commits:** `5d9aa7db`, test `f7925d86`, merge `1959db36`.
- **Upstream:** no issue or pull request recorded.
- **Effect:** oracle, 10000 seeds. Flex mismatch steps and seeds 14334 / 3530 to
  14281 / 3513, non-finite 64 / 33 to 21 / 8. Grid mismatch 14929 / 3744 to
  14887 / 3729, non-finite 48 / 26 to 15 / 5. No seed that passed now fails. The
  instruction effect is not recorded.

### Four `Node` accessors inline

- **Slow:** flex sizing reads `processDimensions`, `resolveFlexGrow`,
  `resolveFlexShrink` and `isNodeFlexible` for each child in several passes,
  and each read was a call into another file.
- **Changed:** the bodies moved from `yoga/node/Node.cpp` to `Node.h`, unchanged.
- **Commits:** `df236e98`, merge `4e024b50`.
- **Upstream:** none.
- **Effect:** 45 scenarios against `6a022db7`, GCC: instructions -2.71% in
  total, `nested-10000 full` -4.93%, linked benchmark text +5,496 bytes. Layout
  hashes and allocations unchanged. At the merge, instruction cache misses rose
  on nested trees (12,675 to 19,780 on `nested-2000 full`), while estimated
  cycles still fell. The library text grew by 6,966 bytes.

### Flex factors read once

- **Slow:** `Node::resolveFlexGrow` and `resolveFlexShrink` looked up a style
  value to see if it was set and again to use it, up to three times.
- **Changed:** each value is read once. The web default of `flex-shrink` is
  returned before `flex` is read. `Node::setLayout` moved to `Node.cpp`: inlined
  into the layout file, it changed what GCC inlined there. `yoga/node/Node.h` and
  `Node.cpp`.
- **Upstream:** none.
- **Effect:** no layout change. Of 67 bench scenarios against `fbe4245b`, with
  the [depth record](#trees-shared-between-threads) in the same library, 58 take
  fewer instructions and none takes more: full layouts 0.14% (flat) to 1.9%
  (lists) fewer.

### Edges of a flex direction

- **Slow:** `flexStartEdge`, `flexEndEdge` and `dimension` ended in a fatal
  error for a direction that is not one of the four. No style can hold one: it
  keeps the direction in two bits. The branch kept GCC from inlining these
  one-line functions in some callers.
- **Changed:** they choose with `isRow`, without that branch.
  `yoga/algorithm/FlexDirection.h`.
- **Upstream:** none.
- **Effect:** no layout change. Of 67 bench scenarios against `38c85089`, 58 take
  fewer instructions, 0.7% to 3.9%, and none takes more. Over 30 function orders,
  cycles of a full layout fall 4.9% (nested) and 2.5% (flat), and those of a
  changed leaf with text 2.2%.
- **Tried and left out:** the same change in the four edge functions of
  `Style.h`. All 67 scenarios took fewer instructions, but the cycles rose again:
  3.2% below the base for nested trees and none for flat ones.

### Flex-line items in an inline buffer

- **Slow:** every flex line of every container allocated a list.
- **Changed:** one buffer for each flex pass, inline for up to 16 items
  (`FlexLineItems`). The sorted child list is built only when `order` needs it.
- **Commits:** `71bb0cbc`, merge `1d467184`.
- **Upstream:** fixes the report in react/yoga#2232.
- **Effect:** a relayout of 2000-node nested and text trees allocates nothing. A
  `nested-10000` layout goes from 11,739 allocations to 0. A line of more than 16
  items still allocates one buffer. Instructions fall by up to 0.7% on nested
  trees. The stack frame of `calculateLayoutImpl` grows by 160 bytes.

### Children walked without containers

- **Slow:** children out of `order` were copied into a list on every layout.
  MSVC's debug standard library also allocated on every walk of a node's
  children, because the iterator held a `std::forward_list`.
- **Changed:** up to 16 children are sorted in an inline array
  (`OrderedChildren.h`). The iterator keeps its own linked stack
  (`LayoutableChildren.h`). Flattening, sorting and the measurement of a root
  with percentage-width children are functions that are never inlined.
  Flattening and sorting are in `OrderedChildren.cpp`, so the library holds one
  copy of them and not one per file that orders children.
- **Commits:** `7dd7ee63`, `9d415577`, `900620a3`, `d69bdd26`, `ec112ed7`.
- **Upstream:** none recorded.
- **Effect:** no layout change: the determinism hash and the oracle output are
  the same. A layout with up to 16 children out of `order` no longer allocates,
  and MSVC Debug passes the allocation tests. 45 scenarios against `7a01af0d`:
  all run fewer instructions, flat full layouts -1.8%. A level of recursion uses
  128 to 288 more bytes of stack
  ([layout algorithm](reference/layout-algorithm.md#stack)).

### Grid placement that skips what it cannot find

- **Slow:** to place each grid item, auto-placement compared every place it
  tried with every area already placed. The cost grew with the square of the
  items, and with `dense` packing with the cube.
- **Changed:** areas above the search are out of it, and a `dense` search starts
  where an item that needs no more room was placed
  (`yoga/algorithm/grid/AutoPlacement.cpp`,
  [decision](decisions/0046-grid-placement-search.md)).
- **Commits:** this change.
- **Upstream:** has the same cost. None recorded.
- **Effect:** no layout change: 2 million random grids get the same places. A
  layout of a grid of 200 items takes 35% fewer instructions, one of 1,000 items
  64% fewer, and a `dense` one of 1,000 items goes from 1,187 to 4.7 million.

### Grid searches that met areas out of their reach

- **Slow:** in a row with many columns, in `dense` packing without an item of one
  cell or with items locked to columns, and beside an item of several rows, the
  search for a place still compared with every area placed before.
- **Changed:** the areas within reach are linked in the order of their rows, and
  one leaves the list when no later search can meet it
  (`yoga/algorithm/grid/AutoPlacement.{h,cpp}`,
  [decision](decisions/0050-grid-areas-within-reach.md)).
- **Commits:** `609a6fa00`.
- **Upstream:** has the same cost. None recorded.
- **Effect:** no layout change. A table of 20 rows runs 3,265 instructions
  for each cell with 365 columns, where it ran 6,635, and 3,397 with 4 columns,
  where it ran 3,517.

### Lanes that sized every item in every place

- **Slow:** grid lanes size their tracks before they place their items, so an
  item without a position counted in every track it could take, as one sizing
  item for each. Time and memory grew as items times tracks, and 16,000 items in
  16,000 tracks ran out of memory.
- **Changed:** an item that another one covers adds none, an item is measured
  only for what a track takes from it, and the search for a lane takes the
  largest position of each span once
  (`yoga/algorithm/grid/{GridLanesLayout,TrackSizing}.cpp`, `TrackSizing.h`,
  [decision](decisions/0051-lanes-covered-items.md)).
- **Commits:** `992e92f52`, `10916c2ac`, `9d709a136`.
- **Upstream:** has the same cost. None recorded.
- **Effect:** no layout change. A first layout of 1,000 items in `auto` tracks
  runs 3,212 instructions for each item in 3 tracks and 3,402 in 30, where it
  ran 5,563 and 32,306.

### A cost that grew with the siblings or the named areas

- **Slow:** `YGNodeFreeRecursive` and `YGNodeRemoveChild` searched or shifted the
  whole child list for each child, `YGNodeSwapChild` of the fork searched it,
  the count of children through `display: contents` copied an iterator and its
  heap list at each step, and a grid item placed by name read the list of areas
  from its start. `YGNodeFreeRecursive` also read a child that the list held
  twice after it had freed it.
- **Changed:** a node remembers whether it may list a child twice and only then
  is a list searched again, a tree is freed without shifting its lists, the
  iterator is incremented in place, and from 16 areas and 16 items the names go
  into a table without allocation (`yoga/YGNode.cpp`, `yoga/node/Node.{h,cpp}`,
  `yoga/algorithm/grid/AutoPlacement.cpp`,
  [decision](decisions/0047-cost-per-child.md),
  [study](spikes/2026-12-23-growth-with-size.md)).
- **Commits:** `370070c49`, `7086e7ed8`, `731ea2c3c`, `c9abfac78`, `a7a3f41eb`,
  `3b7f56445`, `8cfbc0d6b`, `f01a4df1c`, `375ab463d`, `99d67f060`, `9b0ea4678`.
- **Upstream:** has the costs of the free, the removal, the count and the names,
  and the use after free. It does not search on a swap. None recorded.
- **Effect:** no layout change: 2 million random grids get the same layouts.
  Instructions per item at 1,000 and 16,000 items: a swap of each child 5,423 and
  80,422 to 426 and 425, a recursive free 1,014 and 6,669 to 566 and 595.
  `sizeof(yoga::Node)` stays 680.

### No call for an event that nobody listens to

- **Slow:** layout publishes an event for each node it visits, and each one was a
  call that found an empty list of subscribers.
- **Changed:** `Event::publish` looks at the list before the call
  (`yoga/event/event.h`). A subscriber gets the same events. The call reads the
  list with acquire order, so a thread that sees a subscription also sees what is
  in it.
- **Commits:** this change.
- **Upstream:** none recorded.
- **Effect:** no layout change. The 58 benchmark scenarios without grids take 1.2%
  to 2.8% fewer instructions, and a layout with nothing to do 56 of 713 fewer.
  Cycles on hardware over 30 function orders, with the change above: 1.8% to 3.4%
  fewer in five scenarios.

### A fixed type for the C enums in C++

- **Wrong:** outside Apple, the complement of an erratum flag was not a valid
  value of its enum, which is undefined behaviour in C++17.
- **Changed:** in C++, the public enums have the type `int`
  (`yoga/YGMacros.h`). Size, alignment and calling convention do not change. C is
  unchanged.
- **Commits:** `50059847`.
- **Upstream:** none recorded.
- **Effect:** no layout change. A constant expression with the complement now
  compiles with Clang.

### `max-content` sizes

- **Wrong:** `width`, `height` and `flex-basis` accepted `max-content`, and
  layout ignored it.
- **Changed:** they are honoured ([reference](reference/max-content.md)). The
  path for other items was then made cheaper.
- **Commits:** `9ed32cea`, `2fd9b858`, `d9b6a2e4`.
- **Here:** a `min-*` or `max-*` set to `max-content` on its own changes
  nothing. A resolved size is held in `Style` for one pass
  ([decision](decisions/0017-max-content-processed-override.md)).
- **Upstream:** react/yoga#2228, which supersedes #2012.
- **Effect:** no determinism tree changes. A tree that uses `max-content` can
  change under Classic: see the
  [decision](decisions/0016-classic-exceptions.md).

### Percentage flex bases follow the container

- **Wrong:** without the `ContentSizedPercentWidthUnresolved` erratum, a stored
  flex basis stayed when the size it was resolved against changed.
- **Changed:** it is resolved again
  ([reference](reference/percentage-flex-basis.md)).
- **Commits:** `0d4ac46e`.
- **Upstream:** react/yoga#2188.
- **Effect:** 15 determinism trees change, all without the erratum.

### Grid lanes alignment

- **Wrong:** `center` and `end` did not move an item into the free space after it
  in the stacking axis.
- **Changed:** they do ([reference](reference/grid-lanes.md)).
- **Commits:** `d0ce6a27`.
- **Upstream:** react/yoga#2136.
- **Effect:** 15 determinism trees change, 16 with Classic forced. All use the
  `GridLanes` feature.

### Rounding of cached text nodes

- **Wrong:** at a large scale factor, a measured text node grew by a pixel on a
  relayout.
- **Changed:** a size that is the float nearest to a whole pixel is whole
  ([reference](reference/rounding.md)). Other nodes skip the check.
- **Commits:** `75bf308f`.
- **Upstream:** react/yoga#2054.
- **Effect:** no determinism tree changes. All 45 scenarios run fewer
  instructions.

### Overflow from float rounding

- **Wrong:** a flex line whose items fit could report overflow.
- **Changed:** a small deficit is summed again in double
  ([reference](reference/had-overflow.md)).
- **Commits:** `a58ea1ae`.
- **Upstream:** react/yoga#2200.
- **Effect:** no determinism tree changes. Flex layout runs fewer instructions.

### Item limits and the owner size in the cache

- **Wrong:** with bit 7, a flex container kept item limits resolved against an
  owner that was resized since ([cache](reference/measurement-cache.md)).
- **Changed:** its entry records the owner sizes its items read and holds under
  another one only if none did. Bit 22 restores the old reuse
  ([decision](decisions/0029-item-limits-in-the-cache-key.md)).
- **Commits:** merge of percent-bounds-cache, squashed.
- **Upstream:** none.
- **Effect:** with the next entry and
  [exact sizes](#exact-available-sizes-of-a-container), against `f1255c32`.
  Oracle, 10000 seeds, mismatch steps and seeds: flex 161 / 105 to 11 / 7, grid
  189 / 100 to 15 / 10, extended 334 / 220 to 298 / 200, clones 47 / 42 to
  42 / 37, clone grid 5 / 4 to 4 / 3, and no flex or grid seed that passed fails.
  With [a minimum above the maximum](#a-minimum-above-the-maximum) in the same
  library: flex 11 / 7, grid 11 / 9, extended 292 / 198, clones 42 / 36, clone
  grid 3 / 2.
  39 of the 480 flat determinism trees change, each to what a layout that reuses
  nothing gives, and none with `Classic` forced. Tree 217 changes for this entry,
  and 212 for this one and the next. Of the 67 bench rows, 60 take fewer
  instructions, a list with a cloned path to a changed leaf 9% to 12% fewer. The
  flat full and root resize rows take 0.14% to 0.31% more, and the row that
  resizes a root by 1/32768 now lays it out again
  ([cost](spikes/2026-12-22-cache-check-cost.md)).

### Measurements moved by a limit

- **Wrong:** a measured node whose minimum or maximum moved its size answered
  requests for that size, so text kept the height of another width.
- **Changed:** such an entry answers its own request only. Bit 22 restores the
  old reuse ([decision](decisions/0030-moved-sizes-answer-one-request.md)).
- **Commits:** merge of percent-bounds-cache, squashed.
- **Upstream:** none.
- **Effect:** with the figures of the entry above, determinism trees 4, 15, 17,
  20, 23, 24, 27, 45, 46, 58, 63, 76, 81, 82, 93, 96, 105, 118, 147, 163, 192,
  199, 200, 206, 214, 216, 225, 227, 228, 247, 338, 358, 361, 426 and 450 change
  for this one.

### Index checks

- **Wrong:** an out-of-range child or grid track index wrote past storage.
- **Changed:** it is a fatal error ([reference](reference/index-checks.md)).
- **Commits:** `ec12b4de`, `6baa50a2`.
- **Upstream:** react/yoga#1971, #1973.
- **Effect:** no layout change.

### Width and height resolved when the style changes

- **Slow:** layout worked out the processed width and height of every node, from
  the size and its limits, each time it visited the node.
- **Changed:** `Style` keeps both values, and its three setters for size, minimum
  and maximum update them ([style](reference/style.md)).
- **Commits:** `0371283b`, `4751f9a9`.
- **Upstream:** none recorded.
- **Effect:** 45 scenarios against `edf72b66`, GCC: 0.9% to 8.4% fewer
  instructions, none slower. Cycles on hardware, over 8 function orders: 2% to
  8% fewer on nested and flat trees and on a first layout of text; a text
  relayout is unchanged within the noise
  ([figures](spikes/2026-12-21-style-memo.md#cycles-on-hardware)). Results are
  identical. `Style` grows from 160 to 176 bytes and `Node` stays at 688.
- **Decision:** [0010](decisions/0010-processed-dimensions-in-style.md).

### Rarely used node data in a block of its own

- **Heavy:** every node carried three callbacks and two min-content sizes that
  few nodes set.
- **Changed:** they moved to a block allocated when one of them is first set
  ([node storage](reference/node-storage.md)).
- **Commits:** `ab941064`, tests `309c3cec` and `815bf07f`.
- **Upstream:** none.
- **Effect:** `Node` goes from 688 to 664 bytes. A node that sets one of the
  values pays one allocation of 32 bytes. 45 scenarios against `5c672834`: GCC
  -0.02% to +0.04% instructions, Clang 0.00% to +0.02%. Cycles on hardware do
  not change beyond the noise. Results are identical.
- **Decision:** [0011](decisions/0011-rare-node-data.md).

### Margins, borders and paddings on a cached layout

- **Wrong:** a layout answered from a cache kept the margins, borders and
  paddings of whatever visit wrote them last, a measurement included. Percent
  edges depended on the history of the tree. A measure callback of the
  min-content probe, and a baseline callback after a cached measurement, could
  read another call's edges.
- **Changed:** a cache hit rewrites owner-dependent edges, a measurement puts
  the previous ones back, and every callback reads the edges of its call
  ([layout edges](reference/layout-edges.md)).
- **Commits:** `e2574cb9`, `0333ffe0`, `c002fd00`, `6a5b566b`, `45e43297`,
  `de513419`, `1f723a2d`, `a0c0190e`.
- **Upstream:** none recorded.
- **Effect:** oracle, 10000 seeds. Flex mismatch steps and seeds 14281 / 3513 to
  12267 / 2952, grid 14887 / 3729 to 12441 / 3053. Positions and sizes of a
  fresh tree do not change; some of its reported margins and paddings do. Up to
  3.0% more instructions ([figures](spikes/2026-12-21-cached-edge-designs.md#the-design-in-use)).
- **Decision:** [0020](decisions/0020-edges-on-cached-layouts.md).

### Pixel rounding from unrounded absolute edges

- **Wrong:** positions were rounded relative to the parent and sizes from
  absolute edges, so boxes that touched could separate or overlap. A subtree that
  was not laid out again was rounded from its own rounded values, so a live tree
  could differ from a new one. A node type change did not mark the node dirty.
- **Changed:** one pass writes the public values from the unrounded layout
  (`yoga/algorithm/PixelGrid.cpp`) and clones a shared node before it changes
  it. See [rounding](reference/rounding.md). The erratum
  `PixelGridRoundingFeedsLayout` restores the old results.
- **Also edits:** `enums.py` and the generated enums,
  `gentest/src/buildLayoutTree.ts`, `tests/NodeSizeTest.cpp`,
  `website/docs/getting-started/configuring-yoga.mdx`,
  `yoga/numeric/Comparison.h` (names the tolerance), and the generated rounding and static-position tests
  in C++, Java and JavaScript.
- **Flags:** rounding sets `hasNewLayout` on each node whose public values it
  changes and on the way to it
  ([reference](reference/layout-algorithm.md#the-new-layout-flag)). A cached
  subtree that a move rounds differently changes without being laid out.
- **Commits:** from `e1e4332c` on `rounding-final`.
- **Upstream:** react/yoga#2067, react/yoga#2215, and the open
  react/yoga#2068.
- **Effect:** default output changes. History oracle, 10000 seeds, mismatch
  steps and seeds against `a40d0dbd`, with the two entries below: flex 12180 /
  2929 to 10910 / 2449, grid 12022 / 2984 to 10561 / 2391, non-finite unchanged.
  Extended pass `mismatch` 4159 / 1266 to 3777 / 1094, `grid` 47980 / 5880 to
  1322 / 387, `clone-mismatch` 538 / 343 to 500 / 313, `clone-grid` 6044 / 2776
  to 163 / 102. No seed that passed now fails. Flex seed 2893, which fails on
  both, first fails one step earlier because of a flex basis kept from an earlier
  layout, which rounding used to hide. 405 of the 480 2D determinism trees
  change, all through this rounding: with bit 16 forced on, the total is that of
  `a40d0dbd`. The depth and `Classic` totals do not change. `Node` grows by 16
  bytes. The instructions are in
  [Round only the subtrees that changed](#round-only-the-subtrees-that-changed).
- **Decision:** [0024](decisions/0024-pixel-rounding.md).

### A layout started on a node with a parent

- **Wrong:** `YGNodeCalculateLayout` on a node that has an owner, answered from
  the cache, wrote the node's unrounded size over its public size, and only a
  root was rounded again: two equal calls gave 33 and then 33.4. A measured
  leaf answered from a cached measurement of another size got that size, not
  rounded. And the root's cached layout kept what an inner layout had written,
  so the next layout of the root differed from that of a new tree.
- **Changed:** `calculateLayout` in `CalculateLayout.cpp` keeps the public size
  where the node's size stays, lays it out and rounds it where the size differs,
  and drops the owners' cached layouts after any layout that writes
  ([reference](reference/layout-algorithm.md#a-layout-started-below-the-root)).
  It has no erratum: the old results depended on what had been laid out before.
- **Upstream:** `b38f9324` writes the same unrounded size and keeps the owners'
  cached layouts.
- **Effect:** an inner layout answered from the cache costs 382 instructions
  against 364 on `a40d0dbd`, and the owners keep their layouts. After one that
  writes, the next layout of the root lays out the path to the node again.
- **Decision:** [0025](decisions/0025-round-only-changed-subtrees.md).

### Round only the subtrees that changed

- **Missing:** rounding visited every node on every layout.
- **Changed:** each node keeps the part of a pixel it was last rounded at and a
  stamp, and the pass skips a subtree that would come out the same
  ([when it runs](reference/rounding.md#when-it-runs)). New files
  `yoga/node/RoundingEpoch.h` and `SharedMark.h`. Also edited:
  `AbsoluteLayout.cpp`, `CalculateLayout.cpp`, `grid/TrackSizing.cpp`,
  `Config.cpp`, `Node.{h,cpp}`, `YGNode.cpp` and `LayoutResults.{h,cpp}`.
- **Commits:** from `fb730ba2` on `rounding-final`.
- **Upstream:** none.
- **Effect:** same results. `LayoutData::roundedNodes` counts the nodes a pass
  computed. Bench, 67 scenarios against `a40d0dbd`, which has none of the three
  entries above, GCC: 64 take fewer instructions, down to -78 %
  (`nested-10000-leaf-style`), and the three full text layouts take 0.05 % to
  0.07 % more ([study](spikes/2026-12-22-round-only-what-changed.md), measured
  against `45542072`).
- **Decision:** [0025](decisions/0025-round-only-changed-subtrees.md).

### An optional depth axis

- **Missing:** layout had two axes, so 3D content took no part in it.
- **Changed:** depth styles and `YGNodeCalculateLayout3D`, which finds the depth
  and z of each node after the 2D layout ([depth](reference/depth.md)). New
  files `yoga/YGNodeDepth.{h,cpp}`, `yoga/algorithm/CalculateDepth.{h,cpp}` and
  `yoga/node/NodeDepth.h`. Edited: `yoga/node/Node.{h,cpp}`, `NodeRareData.h`,
  `LayoutResults.{h,cpp}`, `yoga/YGNode.cpp`, `YGNodeStyle.cpp`, `Yoga.h` and
  `module.modulemap`.
- **Commits:** `3de049db`, `4f649886`, `1b490d08`, `2d871979`, `b89dd71e`,
  `23e6699b` and `9ad7e1cf`, tests `a423d363`, `11536c84`, `e697525b`,
  `0c79e701`, `a034e671`, `d14e96ae`, `51d8d292` and `c3925646`, oracle
  `14c2e7bb`, determinism `547883ff`.
- **Upstream:** none.
- **Effect:** a tree without depth keeps its node sizes and the 2D layout
  algorithm. Inserting, swapping, setting and copying the style of nodes check
  for depth. A node with a block of rarely used data has 8 more bytes in it.
- **Checked:** the [determinism program](../determinism/README.md) records a
  second hash, of depth and z, and CI compares it between platforms.
- **Decision:** [0015](decisions/0015-depth-after-the-2d-layout.md).

### Depth limits and a 3D measure function

- **Missing:** a leaf never learned how much depth it was offered, so 3D content
  could not shrink to fit.
- **Changed:** `YGNodeSetMeasureFunc3D`; a pass before the 2D layout offers each
  such leaf the depth around it and marks dirty only the leaves whose limit
  changed ([depth](reference/depth.md#depth-limits-and-3d-leaves)). Edited:
  `yoga/YGNodeDepth.{h,cpp}`, `yoga/algorithm/CalculateDepth.{h,cpp}`,
  `yoga/node/NodeDepth.h`, and `yoga/node/Node.cpp`, where a new measure function
  and a dirty node drop what the record kept.
- **Commits:** `e2dcbc36`, `acc64c89` (no offer pass without a 3D leaf) and
  `f4aabddb` (GCC inlining), `9e451750` (a `display: contents` leaf, test
  `7a9760a8`), tests `c459a0ad`, oracle `40a49284`.
- **Upstream:** none.
- **Effect:** none without a 3D measure function: the 2D layout code is
  unchanged. A depth record grows from 88 to 128 bytes. With `--depth` the oracle
  now measures leaves in 3D, and counts a depth that differs from a new tree's
  only where the 2D boxes agree.
- **Checked:** `tests/YGNodeDepthMeasureTest.cpp`, the random 3D leaves of
  `tests/YGNodeDepthSolverTest.cpp`, and the
  [history experiment](spikes/2026-12-22-depth-limits-history.md).
- **Decision:** [0043](decisions/0043-depth-limits.md).

### Floating-point contraction off in the library's build

- **Wrong:** GCC and Clang may join a multiply and an add into one FMA, which
  rounds once. On arm64, where FMA is always present, an app that built the
  library without `-ffp-contract=off` got different layout bits.
- **Changed:** `yoga/CMakeLists.txt`, `javascript/CMakeLists.txt` and
  `Package.swift` turn contraction off for the library's sources, and fast math
  with it: `-ffast-math` assumes no NaN, which is Yoga's undefined value
  ([build](reference/build.md#floating-point-contraction)).
- **Upstream:** none recorded.
- **Effect:** GCC, `-march=x86-64-v3` and no user flag: the determinism hash
  goes from `0ab51582...` to `c542720f...`. The default x86-64 build compiles
  to the same code, so instruction counts do not change.
- **Decision:** [0012](decisions/0012-library-sets-fp-contract.md).

### Children replaced by `YGNodeSwapChild`

- **Wrong:** the replaced child kept pointing at its owner, and used freed memory
  once the owner was gone. The owner stayed clean, so its next layout could
  answer from the cache and leave a new child without a size.
- **Changed:** a replaced child that only this node owns is taken out as by
  `YGNodeRemoveChild`. The node is marked dirty unless the new child is a clean
  copy of the replaced one, made since the last layout
  ([when the cache holds](reference/measurement-cache.md#a-child-replaced-by-ygnodeswapchild)).
  `yoga/YGNode.{h,cpp}` and `yoga/node/Node.{h,cpp}`.
- **Commits:** `f3d89b32`, `b8910907`, `151d42bf`, `4503fc5b`, `9dc626f0` and
  `d06bcc4f`, tests `05763c69`, `23365604`, `11ab5591`, `51cc2333`, `a09e1e29` and
  `0f66d64a`. `19a81c21` orders the clone number between threads: on arm64, copies
  of one node made by two threads could get different numbers, and a swap then
  lost the cache.
- **Upstream:** the code at `b38f9324` does both; no issue or pull request
  recorded.
- **Effect:** a layout with nothing to do takes 10 instructions more (GCC, 779 to
  789 for a flat tree). No other benchmark row rises by 0.1%. `cloneWithChildren`
  of 2,101 nodes and a layout of the clone take 1.28 and 1.35 million instructions
  (GCC, Clang), against 1.07 and 1.18 before and 6.7 and 7.8 if the parent were
  always marked. `Node` keeps its size. The flex and grid oracle results do not
  change. In the extended pass, mismatch steps of clones fall from 660 to 656 on
  three seeds, and no seed is worse.
- **Supersedes:** the consequence of
  [decision 0015](decisions/0015-depth-after-the-2d-layout.md) that a replaced
  node keeps its old owner.
- **Decision:** [swap and the cache](decisions/0018-swap-child-and-the-cache.md).

### The flex basis comes from the request

- **Wrong:** a node stored the flex basis its container computed, and later
  passes and layouts read it back, so a live tree differed from a fresh one
  ([react/yoga#2019](https://github.com/react/yoga/issues/2019),
  [react/yoga#2020](https://github.com/react/yoga/pull/2020)). A column sized to
  fit its content resolved a percentage basis against an indefinite height, and
  `flex: <number>` there stood for `0px`. Under `WebFlexBasis`, a basis stored
  by a pass with no main size became the flex base size of a later pass.
- **Changed:** the basis comes from the request
  ([percentage flex bases](reference/percentage-flex-basis.md)). A percentage
  that a column cannot resolve stands for the item's content, not for its
  `height`. The old rules are the erratum `FlexBasisKeptBetweenPasses`, bit 24,
  part of `Classic`.
- **Commits:** `ced2f8c5`, `8c6fe79d`, `47a3dba2`, `9151a477`, `bdf62661`,
  `313b2ffe`, `a8908222`, `45eb731d`, `bb111e30` and `5568b516`, tests
  `51582ccb`, `1c8fe20f`, `31a9e91e` and `ec473636`.
- **Upstream:** none has a fix for both issues.
- **Effect:** oracle, 10000 seeds, mismatch steps and seeds. On top of the pixel
  rounding above, flex goes from 10910 / 2449 to 161 / 105, grid from 10561 /
  2391 to 189 / 100 and extended from 3777 / 1094 to 334 / 220. No flex or grid
  seed that passed fails. Alone, on `a40d0dbd`: flex 12180 / 2929 to
  1606 / 812, grid 12022 / 2984 to 1804 / 930, extended 4159 / 1266 to
  643 / 407, clones 538 / 343 to 83 / 71, clone grid 6044 / 2776 to
  5831 / 2663. There a few seeds that were clean fail, or fail earlier, because
  of the old rounding
  ([which and why](spikes/2026-12-22-flex-basis-across-layouts.md)). Of 8000
  random flex trees compared with Chrome 159, 7267 match, from 5892, and 7048
  with the default errata, from 5627.
  The determinism hash changes in 114 of the 480 flat trees. With the parts
  reverted in this order, the content instead of the `height` in a column
  explains 18, `flex: <number>` as `0%` none, the contribution with no main size
  26, the definiteness of percentages 12, and no longer reading a stored basis
  the other 58.
  Every bench row costs 0.6% to 3.2% more instructions, with the same results,
  measure calls and allocations: a full layout of nested nodes 2.7%, and
  `no-change` 26 instructions. In CPU cycles, over 40 orders of the functions in
  the library, full layouts of nested nodes cost 0.9% to 1.4% more and a root
  resize 1.5%, with no difference beyond the noise for flat trees. The cost is
  the definiteness that each request now finds and each result keeps
  ([decision 0019](decisions/0019-a-fix-may-cost.md)).
  Together with the pixel rounding and the auto margins below, 60 of the 67 rows
  take fewer instructions than `ada19dd8` and 7 take more. The most is a list
  with a cloned path to a changed leaf, 4.1% to 5.6%, because every row answered
  from its cache is told its definiteness again. In cycles, over 30 orders, that
  is 3.2% ± 0.8 for 200 nodes and 2.4% ± 0.8 for 2000, and a full layout of 10000
  nested nodes costs 0.9% ± 0.9 more.
- **Decision:** [flex basis from the request](decisions/0026-flex-basis-from-the-request.md).

### Grid items are no column items

- **Wrong:** the definiteness rule of the entry above took an item of any box
  with a `column` direction for an item of a column, and a grid's is `column` by
  default. A grid item with a percentage basis had an indefinite height, its
  `height` or stretched size notwithstanding, and after other layouts a child of
  it could be 0 where a new tree gave it 40.
- **Changed:** the items of a grid container, `grid` or `grid-lanes` with its
  experimental feature on, are no items of a column
  ([percentage flex bases](reference/percentage-flex-basis.md)). One predicate
  says whether a box is laid out as a grid, `yoga/algorithm/GridContainer.h`.
  The flex line loop no longer reads again the item that ended a line.
- **Commits:** `aae4dbca`, `19264b64`, `4f4340ee`, `04f73923` and `46b10e00`, tests
  `303ee7fa`, `050eebd6`, `262256ff` and `427e7a77`.
- **Effect:** new trees change only where such an item was taken for a column
  item. Determinism tree 365 changes: a `max-height` of 14% in a lanes item
  resolves now, as in Chrome 159. No oracle seed changes in the flex, grid or
  extended passes. No erratum: the rule was this fork's
  ([0026](decisions/0026-flex-basis-from-the-request.md)), and with `Classic`
  forced no tree changes. The 67 bench rows cost at most 0.06% more instructions
  than on `38c85089`, with the same allocations.
- **Study:** [grid item definiteness](spikes/2026-12-22-grid-item-definiteness.md).

### A grid container reads no `flex-direction`

- **Wrong:** the min-content walk added up or compared a grid's items by its
  `flex-direction` and `flex-wrap`, and a grid in a row was measured without the
  row's width only with `flex-direction: row`. Neither property applies to a
  grid container.
- **Changed:** the walk takes a grid's items to make one row where the grid
  states one row and no more, and one column otherwise. A grid in a row is
  measured without the row's width, as a flex row is. `yoga/algorithm/MinContent.h`,
  `FlexBasis.h` and `GridContainer.h`.
- **Commits:** `e2e12d9a` and `0933f926`, tests `3613e5f0` and `bb8f9666`.
- **Effect:** the measurement changes only without the errata `StretchFlexBasis`
  and `FitContentRowKeepsMaxContentWidth`. The walk runs without
  `MinSizeUndefinedInsteadOfAuto` or `FitContentRowKeepsMaxContentWidth`, and
  also in a wrapping row sized to fit its content with
  `ExperimentalFeature::WebFlexBasis`, under every errata setting. That is the
  one case where `Classic` output changes: there a grid with `row` made the row
  as wide as all its items. No erratum keeps it, since `Classic` keeps the
  geometry of stable behaviour and the feature is experimental
  ([decision 0016](decisions/0016-classic-exceptions.md)). No determinism tree
  changes, with `Classic` forced or not.
- **Left:** a grid with several columns and rows answers with its widest item.
  Chrome 159 gives the width of the columns: 50 for two `auto` or `1fr` columns
  with items 30 and 20 wide, 80 for two 40px columns, and 60 for grid lanes with
  two rows and four items 30 wide, where the engine gives 30.
- **Cost:** on top of [decision 0038](decisions/0038-inline-shape.md), 72 of 103
  bench rows take fewer instructions and 12 rise by 0.11% to 0.27%: `list` full
  layouts and `nested`. No row rises against the commit before both changes.
  The rise is about three instructions for each item in
  `distributeFreeSpaceSecondPass`, in trees that do no work of the fix: GCC
  orders the tests of an item's alignment differently
  ([decision 0019](decisions/0019-a-fix-may-cost.md)). Forms measured, and what
  each gave:

  | Form                                                                  | Result                                |
  | --------------------------------------------------------------------- | ------------------------------------- |
  | The baseline test of `resolveChildAlignment` marked unlikely          | The same 12 rows                      |
  | The same test out of line                                             | 8 rows, up to +0.31%                  |
  | The row's `flex-direction` asked before the grid                      | The same 12 rows                      |
  | Before 0038: the walk rule as a ternary, or out of line               | No better than the form kept          |
  | Before 0038: `gnu::always_inline` on `resolvedMinDimension`           | +1.3% `list` full layouts             |
  | Before 0038: `gnu::flatten` on `sizeFlexLine` alone                   | +1.7% `flat` full layouts, 25 rows up |
  | Before 0038: no clamp in `sizeFlexLine` where the box states no limit | +2.0% `flat` full layouts, 23 rows up |

### Grid lanes without their feature are a flex container

- **Wrong:** grid lanes without `ExperimentalFeature::GridLanes` are laid out as
  a flex container, but four places compared the display with `flex`. A
  percentage basis in an item resolved against a height that a flex column
  leaves indefinite, and `align-self: baseline` in a column put the item at the
  far edge.
- **Changed:** three of them ask `isFlexContainer`
  (`yoga/algorithm/GridContainer.h`): `Align.h`, `CalculateLayout.cpp` and
  `isHeightFitContentIndependent` in `FlexBasis.h`. The fourth,
  `isColumnStretchEdge`, still compares: no layout differs there, and asking cost
  0.14% to 0.2% instructions in deep flex trees. `Align.h` reads the display
  only for an item aligned by its baseline, so flex trees pay nothing.
- **Commits:** `fd1cc690` and `24e0d0a0`, tests `c30befdc` and `756c132a`.
- **Effect:** only trees with `grid-lanes` and the feature off change, to what
  `display: flex` gives. No erratum: the feature is experimental
  ([decision 0016](decisions/0016-classic-exceptions.md)).

### Auto margins in the item's direction

- **Wrong:** `Start` and `End` auto margins of an item were mapped with the
  container's direction, which browsers do not do. The flex main axis also
  counted them with the direction of the container's owner and placed them with
  the container's own. Where the two differ, a line could divide free space by
  zero: sizes became infinite or NaN, or the layout stopped on the assertion
  that an indefinite available height goes with `MaxContent` sizing.
- **Changed:** they follow the item's own direction
  ([auto margins](reference/auto-margins.md)). Bit 21,
  `FlexAutoMarginUsesContainerDirection`, keeps the old mapping; the division is
  guarded with it too.
- **Commits:** `4fcdaf86`, `5a5def92` and `c57dfe3d`.
- **Upstream:** none recorded.
- **Effect:** layout changes only for an item with an auto margin and `Start`
  or `End`, whose direction differs from the container's or the container's from
  its owner's. Determinism trees 248 and 330 change, and bit 21 gives the old
  total back. Oracle, 10000 seeds: on top of the two changes above, no pass has
  an infinite or NaN size any more, where flex had 21 / 8 steps and seeds, grid
  14 / 4 and extended 14 / 5, and the mismatch counts stay the same. Alone, on
  `a40d0dbd`, flex went from 12180 / 2929 to 12165 / 2930 and grid from 12022 /
  2984 to 12010 / 2982: flex seeds 4597 and 9138 and grid seed 9327 newly failed
  because of an older fault, and pass on top of the changes above.
- **Cost:** 46 scenarios against `a40d0dbd`, none with more instructions. Clang:
  flat trees 8% to 10% fewer, text trees 1% to 5% fewer, nested trees up to 0.4%
  fewer. GCC: flat trees 9% to 12% fewer, text trees 2% to 6% fewer, nested
  trees 0.2% to 1.6% fewer ([cost study](spikes/2026-12-21-auto-margin-cost.md)).
- **Decision:** [auto margin direction](decisions/0027-auto-margin-item-direction.md).

### Shared children that switch to `display: contents`

- **Wrong:** a change of display counted the `display: contents` children again
  for the owner of the node only. A clone that held the node, or a tree whose
  child `YGNodeSetChildren` or `YGNodeSwapChild` had given to another, kept the
  old count: its layout ended the process (`availableWidth is indefinite ...`),
  and in a release build the flex line was sized from the old count.
- **Changed:** a node counts a shared child when the child becomes its own, and
  takes only its own children from the count. A pass whose copies change its
  number of layout children starts again. `Node::setStyle` also counts again.
  `yoga/node/Node.{h,cpp}`, `yoga/YGNodeStyle.cpp` and
  `yoga/algorithm/CalculateLayout.cpp`.
- **Commits:** `8cda5663`, `718237cc`, `d454fda6`, `7e6a0e4b` and `3042fa7c`,
  tests `19502775`, `dbf463cd`, `c2340692`, `73df616a`, `7d567fd3`, `0f94d2d1`,
  `6cc1f5b9`, `35d1bbc3`, `0f076901` and `cc7f57cb`.
- **Upstream:** `314274da` does the same; no issue or pull request recorded.
- **Effect:** no layout of a fresh tree changes: the oracle gives the same result
  for each seed and `Node` keeps its size. Of 60000 random histories with
  clones, 42 ended the process before and none does now. Of 67 bench scenarios,
  41 take fewer instructions and none more than 0.07% more, a full layout of a
  list.
- **Decision:** [shared children](decisions/0032-shared-children-in-clones.md).

### Static position of a grid's absolute child

- **Wrong:** `flex-direction` and `flex-wrap` moved an absolute child of a grid,
  a static grid placed it in its padding box, and it kept edges from an earlier
  right-to-left or flex layout, or from an earlier pass of the same one.
- **Changed:** css-grid-1 §9.2, as browsers do
  ([decision](decisions/0021-grid-absolute-static-position.md)). The
  `GridAbsoluteLegacyStaticPosition` erratum keeps the old position of a new
  tree.
- **Commits:** `6a47a4ee`, `ee733d27`, merge of absolute-static-offset.
- **Upstream:** not sent.
- **Effect:** 78 determinism trees change, all grid trees. With `Classic` forced,
  tree 323 changes, through
  [a value that grew with every pass](reference/errata.md#changes-that-classic-does-not-undo).
  Oracle, 10000 seeds: grid mismatch steps and seeds 12441 / 3053 to 12091 /
  3012, and no seed that passed now fails. Flex and extended do not change.

### Grid areas of absolute children

- **Wrong:** the grid lines of an absolutely positioned child of a grid selected
  nothing, so its containing block was the padding box.
- **Changed:** css-grid-1 §9.1, as browsers do
  ([reference](reference/grid.md#absolute-children),
  [decision](decisions/0052-grid-areas-of-absolute-children.md)). The
  `GridAbsoluteLegacyStaticPosition` erratum now keeps the lines ignored too.
  A grid or grid lanes without items also has no implicit track, so that no
  line past the explicit grid can be selected; an empty one with
  `grid-auto-columns: 20px` was 20 wide and is now 0, as in Chromium. The same
  erratum keeps the track. `AutoPlacement.cpp` and `GridLanesLayout.cpp`.
  `yoga/algorithm/AbsoluteLayout.{h,cpp}`,
  `yoga/algorithm/grid/GridLayout.{h,cpp}`, `AutoRepeat.{h,cpp}` and
  `GridLanesLayout.cpp`.
- **Commits:** `fb1ce6e8`, `378b3e23`, `91bd1aaf`, `12e14ec6`, `ee5ce270`,
  `33ffb8ea`.
- **Upstream:** not sent.
- **Effect:** only a tree with an absolute child that sets a grid-placement
  property, below a grid that is its containing block, changes, and a grid
  without items whose size came from its implicit track. A grid with no
  track left and `space-around` now puts its lines at the center, which only
  such a child can see.
- **Recorded results:** 61 of the 480 determinism trees hold such a child and
  change the unforced total: 241, 246, 249, 250, 252, 255, 256, 257, 262, 264,
  265, 267, 269, 270, 277, 285, 286, 288, 295, 299, 300, 305, 306, 311, 316,
  320, 323, 345, 347, 348, 350, 351, 353, 356, 369, 373, 376, 377, 378, 379,
  382, 383, 389, 404, 406, 419, 421, 425, 434, 440, 442, 445, 447, 448, 449,
  453, 455, 458, 467, 471, 475. With the areas switched off in a scratch copy
  the total is the old one. The forced `Classic` and depth totals are the same
  as before. The grid and grid lanes history passes keep their counts; their
  fingerprints change with the results.

### Reuse of nearby sizes

- **Wrong:** a node with a measure function reused a cached result for available
  sizes that round to the same pixel, or for owner sizes less than 0.0001 apart,
  so a live tree differed from a fresh one.
- **Changed:** those sizes must be the same. The erratum
  `CacheReusesNearbySizes` (bit 22, part of `Classic` and `All`) restores the
  old comparisons ([measurement cache](reference/measurement-cache.md)).
- **Commits:** merge of cache-gaps, squashed.
- **Upstream:** the open issue
  [react/yoga#2085](https://github.com/react/yoga/issues/2085) describes the
  pixel rounding. The fix is not sent.
- **Effect:** oracle, 10000 seeds: flex mismatch steps and seeds 12267 / 2952 to
  12180 / 2929, grid 12091 / 3012 to 12023 / 2984, extended 4184 / 1280 to 4159 /
  1266, and no seed that passed now fails. Trees with text run 1.7% to 11.6%
  fewer instructions. Four trees of the determinism program change, 81, 254, 440
  and 464, and none with `Classic` forced.
- **Decision:** [0022](decisions/0022-cache-exact-sizes.md).

### `order` on grid items

- **Wrong:** grid auto-placement and grid lanes placement walked the children in
  document order, so `order` did nothing there.
- **Changed:** both take the items in order-modified document order
  ([css-grid-1 §6.3](https://www.w3.org/TR/css-grid-1/#order-property),
  `grid/AutoPlacement.cpp`, `grid/GridLanesLayout.cpp`). The erratum
  [`GridIgnoresOrder`](reference/errata.md) restores document order, and
  `Classic` includes it. The ordered view now counts `display: contents`
  children before copying them, so the copy is one allocation, in flex too.
- **Commits:** tests `083cdecf`, `e60c6d4e`, `ff5ec484`, fix `52ab4817`.
- **Effect:** a tree without `order` on grid items lays out as before, in 60,000
  random grids a new tree equals one whose children are sorted by hand, and with
  the erratum forced the grid output is the same as before. Oracle, 10000 seeds,
  against `45542072`: flex and extended output is the same and grid goes from
  12023 mismatch steps to 12022, in 2984 seeds, with no seed that passed now
  failing. 46 bench scenarios, GCC: none runs more instructions, and 36 run up to
  0.2% fewer. A layout with `display: contents` children allocates less.
- **Decision:** [0023](decisions/0023-order-on-grid-items.md).

### A minimum above the maximum

- **Wrong:** bounding a size once gave the maximum, and bounding the result again
  gave the minimum. A measured leaf of 200 with an automatic width, a minimum of
  150 and a maximum of 100 got 100.
- **Changed:** the minimum wins on every path
  ([reference](reference/layout-algorithm.md#size-limits)). The new erratum
  `MaxDimensionOverridesMinDimension`, bit 17, keeps the old behaviour.
- **Commits:** `527bfcc5`, `ed74cb37`, `b02fc272`, `71963ff7`, `b061ace5`, tests
  `829b0d2d`, `eb0eadbb`, `b9ec7147`, `57f92327`, `0dc24662` and `e0e24e06`,
  determinism `109674ab`, oracle `da71d0f1`.
- **Upstream:** none recorded.
- **Effect:** only trees with a minimum above a maximum change. Against
  `f1255c32`, 317 of the 480 determinism trees change, and with Classic forced
  none does. Oracle, 10000 seeds, mismatch steps and seeds: flex 161 / 105 to
  152 / 98, grid 189 / 100 to 147 / 84, extended 334 / 220 to 329 / 219. Flex
  seeds 2450, 4480 and 7960 and grid seed 8341 failed with this change alone: a
  definite size reached an owner size that the cache entry did not compare.
  [Item limits](#item-limits-and-the-owner-size-in-the-cache) in the entry fixed
  them.
- **Decision:** [0028](decisions/0028-minimum-wins-over-maximum.md).

### Exact available sizes of a container

- **Wrong:** a node without a measure function reused a result for an available
  size less than 0.0001 away, so a live tree differed from a fresh one.
- **Changed:** the sizes must be the same. Bit 22 keeps 0.0001
  ([decision](decisions/0031-containers-exact-sizes.md)).
- **Commits:** merge of percent-bounds-cache, squashed.
- **Upstream:** not sent.
- **Effect:** determinism trees 320 and 434 change, and none with `Classic`
  forced. The oracle counts are with
  [item limits](#item-limits-and-the-owner-size-in-the-cache). `Config` grows
  from 56 to 64 bytes.

### Children that `YGNodeSetChildren` drops

- **Wrong:** as upstream, it reset and released every child it dropped, also one
  that another node owns. On a clone, which holds the children of its source,
  that destroyed the source's layout: its children read NaN, also after it was
  laid out again, since it stayed clean.
- **Changed:** only a dropped child that the node owns is reset and released, as
  `YGNodeRemoveAllChildren` and `YGNodeSwapChild` do. `yoga/YGNode.cpp`.
- **Upstream:** the code at `b38f9324` resets them all; no issue or pull request
  recorded.
- **Effect:** a caller sees that a dropped child of another node keeps its owner
  and results, so `YGNodeInsertChild` refuses it. Fresh layouts do not change.
  No erratum bit: none is left, and the old result was a destroyed tree.

### Trees shared between threads

- **Wrong:** which calls may run at once on trees that share nodes was not said,
  and taking a shared node reset its depth record, a bit field, while another
  thread could be copying the node. Upstream has no depth record.
- **Changed:** the record moved from `LayoutResults` to an atomic byte of
  `Node`, in padding it had, so the reset and the copy do not race. The sizes and
  the plain memory copy of `LayoutResults` stay. The
  [reference page](reference/threads.md) lists the calls. `yoga/node/Node.h`,
  `yoga/node/NodeAtomic.h`.
- **Effect:** none on layouts. `Node::setLayout` resets the record.
- **Decision:** [the depth record's byte](decisions/0033-depth-record-byte.md).

### Right and bottom edges of a grid item

- **Wrong:** grid and grid lanes place an item by `left` and `top`, so
  `YGNodeLayoutGetRight` and `YGNodeLayoutGetBottom` kept the values of an
  earlier layout in which the container was not a grid.
- **Changed:** both are written, as zero, the value of a new tree. They do not
  report the item's margins, unlike under a flex container. No erratum: only a
  tree with a history changes.
- **Commits:** `909a12e0`, `037a5150`, merge of grid-item-edges.
- **Effect:** no new tree changes and no benchmark row rises by 0.1%. The oracle
  now compares these two edges, so its counts are not those of before. With them
  the engine of `38c85089` has 966 grid mismatch steps in 164 seeds, and this one
  15 in 13. Flex has 16 in 10 with either engine, where 11 in 7 were seen before.
  The 3 flex and 4 grid seeds that are new differ by less than 0.00002 points: a
  text answers with a cached size [up to 0.0001 away](decisions/0022-cache-exact-sizes.md),
  and these two edges are not rounded.

### The overflow flag of the layout a node holds

- **Wrong:** every pass wrote the flag and the cache did not restore it, so a
  relaid tree reported other flags than a new one. A container read its child's
  flag right after flexing it, often from a measure, so it could say `false`
  while an item said `true`. Grid lanes never took its items' flags.
- **Changed:** only layout passes write the flag, and a container collects its
  items' flags after their last layout ([reference](reference/had-overflow.md)).
  `yoga/algorithm/CalculateLayout.cpp`, `FlexLine.cpp`, `FlexBasis.h`,
  `grid/GridLayout.cpp`, `grid/GridLanesLayout.cpp`.
- **Upstream:** not sent.
- **Effect:** no box changes. New trees can report other flags, also with
  `Classic`. No erratum bit.
- **Decision:** [the flag of a layout](decisions/0034-overflow-from-layout-passes.md).

### The `flex` shorthand under web defaults

- **Wrong:** `flex: 1` got an `auto` basis under web defaults, so items started
  at the width of their content.
- **Changed:** the basis is `0%`, also with `WebFlexBasis`
  ([reference](reference/flex-shorthand.md)). Erratum bit 13 restores `auto`.
  `gentest` reads `data-web-defaults` on a fixture.
- **Commits:** `b083d6f0`, test `62eae8ef`.
- **Upstream:** react/yoga#1523.
- **Effect:** fresh layouts under web defaults change. Of 4000 random trees
  with web defaults, Chromium 159 agrees on 2880, 2197 before, and with
  `WebFlexBasis` on 2900. Layouts without web defaults do not change.
- **Decision:** [web defaults](decisions/0039-web-defaults-flex-shorthand.md).

### Sizes that an aspect ratio gives

- **Wrong:** a stretched border-box item came out short by its margin on the
  side the ratio gives. A ratio near the float limits gave an infinite size,
  which became NaN, or a cross size of 0 over a definite one.
- **Changed:** the margin is added to the transferred size. A size past the
  float range is bounded by the maximum, and what is still infinite is no size
  ([reference](reference/aspect-ratio.md)). Erratum bit 18 keeps both old
  results.
- **Commits:** `ee889962`, `1dc8eee2`, `974cc29b`, `52a6d91c` and `a7a7fe34`, tests
  `575adb44`, `beb31076`, `a1824df1` and `d886d2f8`.
- **Upstream:** none recorded.
- **Effect:** fresh layouts change. One 2D determinism tree changes, through
  the margin, and returns with the bit. The oracle fails on the same steps in
  every pass. Of a million random trees with ratios as small as 1e-45 and as
  large as 1e38, those with a NaN or an infinity fall from 135,551 to 10,055,
  and those that end in a failed assertion from 2,675 to 463.
- **Decision:**
  [aspect ratio sizes](decisions/0040-aspect-ratio-transfer-sizes.md).

### A changed configuration below a node

- **Wrong:** a node answered from its layout cache when its own configuration
  had not changed, so a setter on the configuration of a node further down, with
  a configuration of its own, did not show. A point scale set to 0 there left the
  values rounded at the old scale.
- **Changed:** a setter counts the change if a layout has read the
  configuration, `LayoutResults::configVersion` holds the count a cached layout
  is current at, and the cache is asked below a node where the two differ. A
  layout started below the root clears the stamps above it when it finds a
  change. A new point scale factor invalidates rounding under the same
  condition. `yoga/config/Config.{h,cpp}`, `yoga/algorithm/Cache.{h,cpp}`,
  `yoga/node/Node.cpp`, `yoga/YGNode.cpp`.
- **Effect:** a tree lays out like a new one after any configuration change. No
  erratum, because no layout of a new tree changes. The oracle's extended pass
  now also turns the `WebFlexBasis` and `FixFlexBasisFitContent` experiments of
  each configuration on and off. On the same trees it falls from 47 failing
  steps in 23 seeds to 22 in 8, and its grid rule from 21 steps in 13 seeds to 3
  in 2. No seed gains one.
- **Decision:** [a changed configuration](decisions/0036-config-changes.md).

### The list that `YGNodeSetChildren` sets

- **Wrong:** a dropped child got an empty layout and stayed clean, unlike after
  `YGNodeRemoveChild`. The parent was marked dirty even for the list it had, so
  a tree cloned with this call was laid out again. In the Java binding,
  `swapChildAt` left the owner on the replaced child, and `removeChildAt`
  cleared it also when the child was another node's.
- **Changed:** dropped children go through the same release as in the other
  calls. The parent is marked dirty only if some child does not lay out as the
  one at its index
  ([when the cache holds](reference/measurement-cache.md#the-list-set-by-ygnodesetchildren)).
  The Java binding checks the owner. `yoga/YGNode.{h,cpp}` and
  `java/com/facebook/yoga/YogaNodeJNIBase.kt`, which CI compiles and no test
  runs.
- **Upstream:** the code at `b38f9324` does both in C++; no issue or pull request
  recorded.
- **Effect:** cloning a tree of 2,101 nodes child by child with this call and
  laying out the clone takes 1.32 million instructions (GCC -O3), against 8.26
  million before. No erratum: fresh layouts do not change.
- **Decision:** [the child list and the cache](decisions/0037-set-children.md).

### The search for absolute boxes

- **Wrong:** each layout of a containing block looked for its absolute boxes in
  every static node below it, also below nodes that answered from their cache,
  and copied each shared child on the way.
- **Changed:** a static node keeps one bit that says a search found none below it
  ([when it goes away](reference/layout-algorithm.md#absolute-boxes-below-static-nodes)).
  `YGNodeSetAlwaysFormsContainingBlock` tells the nodes above, which also stops
  `YGNodeSwapChild` from taking a copy changed that way for an unchanged one.
  Edited: `AbsoluteLayout.{h,cpp}` and `Node.{h,cpp}`.
- **Commits:** `6e8490af`.
- **Upstream:** no issue or pull request recorded.
- **Effect:** same results, and fewer calls of the clone function. The next layout
  of a static tree after one size changes takes, in thousands of instructions,
  for the four incremental workloads of
  [arewelayoutyet](https://github.com/marc2332/arewelayoutyet):

  | Workload      | Nodes | Before | After |
  | ------------- | ----: | -----: | ----: |
  | `local`       | 1,365 |    269 |    37 |
  | `propagation` | 1,373 |  2,780 | 2,548 |
  | `clustered`   | 4,993 |    954 |   107 |
  | `spread`      | 4,993 |  1,283 |   461 |

  In the static rows of the [bench](reference/benchmark.md), a first layout takes
  0.7% to 2.8% fewer, and one after an edit 4% to 63% fewer. No other row takes
  more.

- **Decision:** [0049](decisions/0049-absolute-search.md).

### An absolute child in a static parent

- **Wrong:** a containing block places the absolute children of the static nodes
  below it from the measured size of their parent. When the cache answered the
  layout above that parent, this was the size of its last measurement. A tree
  laid out at a second size could then differ from a new one: in 3,569 of 600,000
  layouts of random trees with an absolute child, and in 4,301 with errata 8184.
- **Changed:** the size comes from the layout that the parent holds
  (`yoga/algorithm/AbsoluteLayout.cpp`,
  [why](reference/measurement-cache.md#what-a-measurement-leaves-behind)).
- **Commits:** `d331c255`.
- **Upstream:** no issue or pull request recorded.
- **Effect:** none of those layouts differs now, and layouts of new trees do not
  change, so there is no erratum. No bench row changes by 0.01%. In a static
  tree with an absolute box in every container, a layout takes 0.01% to 0.07%
  more instructions.

### Which functions are inlined

- **Wrong:** not a layout fault. GCC's choice of what to inline moved with any
  change to `CalculateLayout.cpp`, so instruction counts of unrelated scenarios
  moved by up to 4 %.
- **Changed:** the functions that run for every line, item or empty leaf are
  flattened, and the cold and recursive ones they call are kept out of line
  (`yoga/algorithm/Flatten.h`, `CalculateLayout.cpp`, `FlexLine.cpp`).
- **Upstream:** no issue or pull request recorded.
- **Effect:** no change of any layout. Fewer instructions, more code
  ([figures](decisions/0038-inline-shape.md)).
- **Decision:** [what is inlined](decisions/0038-inline-shape.md) and
  [the edges and the grid item limits](decisions/0042-inline-edges.md), which
  flattens `setLayoutEdges` and the item constraints of a grid and copies
  `paddingAndBorderForAxis` into its callers.

### Percentages in a min-content width

- **Wrong:** the min-content walk resolved a percentage padding or margin of a
  box below the sized one against the sized box's owner width. css-sizing-3
  §5.2.1 counts it as zero, as Chromium does. The fit-content row, the floor of
  a wrapping row and the contributions of a row's items also left that read out
  of the cache entry, so a live tree differed from a fresh one.
- **Changed:** in a walk for a width, those percentages resolve against nothing.
  No erratum: no bit is free. Under `Classic` only the floor of a wrapping row
  reads a min-content width, with the experimental `WebFlexBasis`, so
  [`Classic` does not undo](reference/errata.md#changes-that-classic-does-not-undo)
  the change there.
- **Commits:** `cde4fc30` and `2fd4333b` (tests), `5fba8206`.
- **Upstream:** its automatic minimum size resolves them against the owner
  width.
- **Effect:** the determinism corpus does not change. Of 8000 random trees, no
  tree stops or starts matching Chromium, with no errata, the default ones or
  `Classic`. The history oracle gives the same flex, grid and grid lanes results
  seed by seed, and its extended pass goes from 22 mismatched steps in 8 seeds to
  19 in 7, and from 5 overflow steps in 3 seeds to 3 in 2 (seed 1162).
- **Decision:** [percentages in a min-content width](decisions/0041-min-content-percentages.md).

### The owner width of a min-content memo

- **Wrong:** a container's memoized min-content held its own padding, and served
  any owner width within 0.0001 of its own. A float residue answered for zero,
  and the flex line froze an item on the difference: 40 px in a live tree where
  a new tree has 0.
- **Changed:** the memo leaves the node's padding and border out, and each read
  adds them, so a memo of a width is never compared. A memo of a height that
  read the width its owner gives matches it exactly, and within 0.0001 under
  `CacheReusesNearbySizes` (bit 22).
- **Commits:** `9c1f2703` (tests), `dfe8a476`.
- **Upstream:** compares within 0.0001.
- **Effect:** only live output. Of 2,000,000 small trees with percentage padding
  and margins, 94 differ from a fresh layout on `81b11008`, 10 with the change
  above alone and 0 with both.
- **Study:** [min-content percentages](spikes/2026-12-22-min-content-percentages.md).

### `YGNodeSetChildren` in linear time

- **Wrong:** it looked for each old child in the new list, so its cost grew with
  the square of the children. A list that named a node twice was accepted, and
  freeing that node left a pointer to freed memory.
- **Changed:** the call walks each list once, and marks each child it takes to
  find a repeat and the children that stay. Unowned children of a node without
  children need no mark. A repeat is a fatal error. The mark is the owner with its
  low bit set, which `getOwner` and a copy of a node drop; layout asks `isOwnedBy`
  and `hasOwner`, which need not. `yoga/YGNode.{h,cpp}`, `yoga/node/Node.{h,cpp}`,
  `yoga/node/NodeAtomic.h` and `yoga/algorithm/`.
- **Upstream:** the code at `b38f9324` searches and accepts repeats; no issue or
  pull request recorded.
- **Effect:** the same 10,000 children cost 0.59 million instructions instead of
  188 million (GCC, release). Building a list of 100 on an empty node costs 3,193
  instead of 3,926. No layout changes.
- **Decision:** [linear child lists](decisions/0044-set-children-linear.md).

### A line whose growing items all freeze

- **Wrong:** where the first pass froze every growing item and left free space,
  the second divided it by a flex factor total of 0, or of what rounding left of
  it: an item without a maximum got an infinite size, and its container NaN, or
  a size in the hundreds of millions. It took a percentage minimum beside a
  maximum, under the default errata or `Classic`.
  With an item left whose factor is far below the others', it was divided by the
  residue: a negative share, or a fraction that depended on the order of the
  items.
- **Changed:** such a line freezes and shares the space as css-flexbox-1 §9.7
  does, until no item is violated
  ([reference](reference/layout-algorithm.md#free-space-with-no-grow-factor-left)).
- **Commits:** `a70474e3`, `43ea400c`, `5ff09afb`, `ad89fb1d`, `0f33c02a` and
  `42f82d8c`, tests `a9bcbcea`, `bcf6065f`, `833ef47a`, `2088e833`, `2f476118`
  and `3fcaf337`.
- **Upstream:** the code at `b38f9324` has it too; no issue recorded.
- **Effect:** only those lines change, and Chrome 159 agrees with the new sizes.
  Where rounding left a total below 0, an item was held at its minimum; it now
  takes the free space. A line where every growing item has a maximum keeps its
  finite result, even where Chrome gives another. Of 40000 histories of the
  fuzzer only the one that was not finite changes. No erratum
  ([errata policy](decisions/0003-errata-policy.md)).
- **Cost:** against `5af9b687` with GCC 16.2, no bench row rises above 0.1% and
  33 of 103 fall, 22 of them by 0.1% to 1.0% (`list` and `text`): a line with
  free space where nothing grows no longer runs the first pass. With Clang 23.1,
  37 rows fall and one rises above 0.1%: `percent-200-owner-noise`, by 26
  instructions (0.13%). Type sizes are the same. `flexStartSize` states its
  copy, or GCC calls it for every item.
  Forms measured, and what they cost:

  | Form                                                       | Over 0.1%                               |
  | ---------------------------------------------------------- | --------------------------------------- |
  | The form kept                                              | None                                    |
  | The test on every line, and a flag per item for negatives  | 17 rows, up to +0.22% (from `e0f37192`) |
  | `std::any_of` asking whether an item grows                 | 5 rows, up to +0.22%                    |
  | Without stating the copy of `flexStartSize`                | `flat` +0.15%, `nested` +0.18%          |
  | The compared total set inside the branch of the first pass | `percent-200-owner-noise` +0.19%        |

### A changed measure function

- **Wrong:** `YGNodeSetMeasureFunc` and `YGNodeSetMinContentMeasureFunc` left a
  laid out node clean, so the next layout kept the sizes of the old function.
- **Fix:** a change of the pointer, also to `NULL`, marks the node dirty
  ([decision](decisions/0045-measure-func-dirty.md)). The Java and JavaScript
  bindings do the same when a host function replaces another.
- **Upstream:** only stores the pointer.
- **Effect:** only live output. The same function set again changes nothing.

### The free space of a line that is only measured

- **Wrong:** a pass that only measures a line, with its cross size given, skips
  the flex step. With `FlexFromClampedFlexBasis` off, the free space was still
  counted again from the sizes the items would flex from, and justification
  centred or ended the items in it. A column around a centred row with a maximum
  width of 60, whose item has a width of 300 and a maximum width of 100, was 0
  wide; Chrome 159 makes it 60.
- **Changed:** the free space is counted again only where the line is flexed
  ([reference](reference/layout-algorithm.md#lines-that-are-only-measured)).
- **Commits:** `109cfcd3`, tests `bafa2d13` and `116746df`.
- **Upstream:** the code at `b38f9324` has it too; no issue recorded.
- **Effect:** only trees with that erratum off change. The default errata and
  `Classic` keep their results. No erratum of its own
  ([errata policy](decisions/0003-errata-policy.md)).

### Limits of a line that none of them changes

- **Slow:** each item of a flexed line had its minimum and maximum resolved
  again wherever its start size was needed: 12 times in a layout for an item of
  a growing row, without `FlexFromClampedFlexBasis`, though on most lines no
  limit changes any item's size.
- **Changed:** a line notes while it is collected whether one does. If none
  does, no item starts frozen, each starts from its flex base size, and the free
  space is not counted again: 5 times for each item.
- **API:** none.
- **Commits:** `a35ac3c5`, `04692b22`, `c0e34e57`, test `6f9aaeb0`.
- **Upstream:** the code at `b38f9324` has it too; no issue recorded.
- **Effect:** no box changes, on 2 million random trees with limits, on the
  Chrome trees at errata 0, 8184 and `Classic`, and on the PanGui trees.
- **Cost:** against `277eb85a`, no bench row rises above 0.1% with GCC 16.2 or
  Clang 23.1. PanGui's `fit_nesting` takes 34% fewer instructions at errata 0
  and `flex_expand_equal_weights` 23% fewer; the first layout of
  `expand_with_min_constraint` takes 0.11% more. The library is 997 bytes larger with GCC
  and 416 bytes smaller with Clang.
- **Decision:** [a line with no clamped item](decisions/0048-flex-line-limits.md).

### A cleared width, height or flex basis

- **Wrong:** `YGUndefined` given to the setter of a width, height or flex basis
  stored a third state beside the default, `auto`. Grid layout asks whether a
  size is `auto`, so it read a cleared one as stated: an item lost its automatic
  minimum size, and in `1fr 1fr` of 300 an `overflow: hidden` item with 500 of
  content took 500 and left 0, where an item never set leaves 150 and 150.
- **Changed:** the six setters store `auto`
  (`yoga/YGNodeStyle.cpp`, [reference](reference/style.md#cleared-values)). The
  oracle clears values, and builds its new trees without setting them.
- **Commits:** `d703950b`, `6c92637d`, `e09b4b58`, `be93e280`, `5e8d8856`,
  `2fd99903`, `6c086fd9`.
- **Upstream:** stores the undefined value; no issue recorded.
- **Effect:** only trees with a cleared width, height or flex basis. Their getters
  now answer `auto`. No erratum: it is a result that depended on history
  ([errata policy](decisions/0003-errata-policy.md)).

Oracle, 10000 seeds, mismatch steps, with the new generator on the engine
before and after the fix: flex 20 and 20, grid 358 and 23, grid lanes 1547 and
3, extended 23 and 23. The generator from before gives its own counts and
fingerprints on the fixed engine in every pass. The flex, grid and extended
baselines are higher than before (16, 15 and 19) because the new draws build
other trees, which meet history faults the engine already had: none of their
shrunk reproductions clears a value.

### `start` and `end` in flex containers

- **Wrong:** in a flex container `justify-content` and `align-content` did
  nothing with `start` and `end`, an item aligned by `start` went to the end of
  its line, and an absolute child at its static position read them as the flex
  pair.
- **Changed:** they are the edges of the writing mode: `flex-start` or `flex-end`
  by whether the axis runs against it, which `row-reverse`, `column-reverse` and
  `wrap-reverse` make it do ([reference](reference/layout-algorithm.md#start-and-end)).
- **API:** none new. The erratum `LegacyFlexLines` (bit 25) keeps the old
  answers.
- **Commits:** `34a1f4ff`, `63ff7d60`, `a28386f8`, `1131d01e`, tests `ea44b193`
  and `7beebfca`.
- **Upstream:** the code at `b38f9324` has it too; `FlexLine.cpp` says "Not yet
  implemented". No issue recorded.
- **Effect:** the 121 containers of the web platform tests that differed from
  Chrome by this alone now match, and none is lost (4,785 to 4,906 of 8,033
  without errata). Of the 8,000 `alignment` trees 5,787 match Chrome, before
  1,970. The boxes are those the engine already gave for the flex keyword of the
  same edge, so the 32 trees that stopped matching show faults of `flex-start`
  and `flex-end` that the old answer hid: baselines under `wrap-reverse` and
  margins. The other five Chrome sets and the `Classic` results do not change.
- **Cost:** the linked library grows by 692 bytes of code with GCC 16.2 and by
  448 with Clang 23.1. Of the 137 bench rows 76 are cheaper
  with GCC, by up to 0.11 %, and none is dearer; with Clang 54 are dearer by at
  most 0.063 % and none is cheaper.
- **Decision:** [`start` and `end`](decisions/0053-flex-start-end.md).

## Tools

The [history oracle](../oracle/README.md) leaves the errata that keep results
between layouts out of the extended pass, runs the same seeds again with them,
and lays out [grid lanes](../oracle/README.md#grid-lanes) trees
([decision](decisions/0035-oracle-strict-errata.md)).

Oracle, 10000 seeds, against `81b11008`, mismatch steps and seeds: flex and grid
do not change. Extended goes from 326 / 210 to 47 / 23, `clone-mismatch` from
48 / 41 to 1 / 1, `clone-grid` from 3 / 2 to 0 and the overflow flags from
18 / 10 to 5 / 3, because the errata that keep results are no longer drawn
there. Its grid rule rises from 15 / 12 to 21 / 13: the rule skips a tree whose
root has `PixelGridRoundingFeedsLayout`, and no tree has it now. The engine did
not change: with the old mask the new runner gives the old counts and
fingerprint. Grid lanes is new, at 7 / 6.

`nacar/bench/` also measures
[cycles on hardware](reference/benchmark.md#cycles-on-hardware) over several
function orders. It is off by default.

## Other upstream files the fork edits

These can conflict on an upstream merge.

| Files                                                               | Change                                                                               | Commits                                                                                                                                           |
| ------------------------------------------------------------------- | ------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------- |
| `CMakeLists.txt`                                                    | The [fork options](reference/build.md#fork-options)                                  | `dad71808`, `2c7abf67`, `6858b3b4`, `2ec6934d`                                                                                                    |
| `yoga/CMakeLists.txt`, `javascript/CMakeLists.txt`, `Package.swift` | Contraction off                                                                      | this change                                                                                                                                       |
| `gentest/src/cli.ts`                                                | Scratch HTML goes to the system temporary directory                                  | `504fa966`                                                                                                                                        |
| `gentest/src/emitters/CppEmitter.ts`, one generated grid test       | A disabled fixture gets the `DISABLED_` prefix, which MSVC accepts                   | `7f6534cb`                                                                                                                                        |
| Several files in `tests/`                                           | Tests free what they allocate                                                        | `a3d817ba`                                                                                                                                        |
| Several files in `tests/`                                           | Float literals in errata conditions                                                  | `e82b6b6b`                                                                                                                                        |
| `tests/`                                                            | New allocation, leak, enum, hidden-subtree and clone tests                           | `f40ac538`, `db38e4c7`, `50059847`, `f7925d86`, `f7c59183`                                                                                        |
| `tests/CMakeLists.txt`                                              | Test discovery may take 120 s, for slow CI runners                                   | `feb7806e`                                                                                                                                        |
| `tests/CMakeLists.txt`                                              | The generated tests are compiled [in groups](reference/build.md#the-generated-tests) | this change                                                                                                                                       |
| `tests/YGMaxContentRootTest.cpp`, one test                          | Frees the tree before the node a swap let go of                                      | `7e4d421d`                                                                                                                                        |
| new `tests/YGNodeSwapChildTest.cpp`                                 | Children replaced by a swap                                                          | `05763c69`, `23365604`, `11ab5591`, `51cc2333`, `a09e1e29`, `9dc626f0`, `0f66d64a`, `d06bcc4f`, `8bcd0545`, `370070c49`, `f01a4df1c`, `375ab463d` |
| `tests/YGNodeSetChildrenTest.cpp`                                   | The cache and the dropped children of a new list                                     | `70c1a8fb`, `4d6feeab`                                                                                                                            |
| `tests/YGNodeSetChildrenTest.cpp`                                   | Linear child lists                                                                   | `fc2bf3c9`, `68cb90dd`, `3aa0c514`, `45a5a2a5`, `6f1ee663`, `8bcd0545`                                                                            |
| `tests/YGSharedTreeThreadsTest.cpp`                                 | Linear child lists                                                                   | `fc2bf3c9`, `1c8f64aa`                                                                                                                            |
| `tests/YGConfigChangeTest.cpp`                                      | Linear child lists                                                                   | `1a13aaad`                                                                                                                                        |
| `tests/NodeSizeTest.cpp`, new `tests/YGNodeDepth*Test.cpp`          | The depth axis                                                                       | with [its commits](#an-optional-depth-axis)                                                                                                       |
| new `tests/YGConfigChangeTest.cpp`, `tests/YGConfigThreadsTest.cpp` | Configurations that change below a node, and on several threads                      | `9df8af92`, `c401cd00`, `5b05f9f5`, `109b9e89`                                                                                                    |
| `tests/YGPersistentNodeCloningTest.cpp`, one comment                | It described the config version that a cache holds                                   | `c401cd00`                                                                                                                                        |
| new `tests/YGCloneContentsTest.cpp`                                 | Shared children that switch to `display: contents`                                   | `19502775`                                                                                                                                        |
| `tests/YGLayoutableChildrenTest.cpp`                                | Tests that copy and replace child iterators, also out of memory                      | `b00f0ef4`, `ef346905`                                                                                                                            |
| `tests/YGOrderTest.cpp`, `tests/util/AllocationCounter.*`           | Order at the inline capacity; an allocation that fails on request                    | `ef346905`                                                                                                                                        |
| `tests/YGGridTemplateAreasTest.cpp`                                 | The first area of a name, and no allocation for one                                  | `c9abfac78`, `a7a3f41eb`, `9b0ea4678`                                                                                                             |
| new `tests/YGGrowthTest.cpp`, `tests/util/InstructionCounter.h`     | The cost of a child does not grow with its siblings                                  | `370070c49`, `7086e7ed8`, `731ea2c3c`, `c9abfac78`, `a7a3f41eb`, `99d67f060`                                                                      |
| new `tests/YGNodeFreeTest.cpp`                                      | The order of the frees and a child listed twice                                      | `731ea2c3c`, `375ab463d`, `9b0ea4678`                                                                                                             |
| new `tests/YGStaticPositionHistoryTest.cpp`                         | The static position of an absolute child, after a second layout and after a sibling  | `d331c255`                                                                                                                                        |
| new `tests/YGAbsoluteSearchTest.cpp`                                | What static nodes remember of a search, against a direct one                         | `6e8490af`                                                                                                                                        |
| `.github/dependabot.yml`, `.github/workflows/nacar-ci.yml`          | The fork's CI and update settings                                                    | `1061dc54`, `afe87323`                                                                                                                            |
