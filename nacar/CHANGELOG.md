# Changelog

What changes for people who use the engine. The format is
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Dates are
`YYYY-MM-DD`. No release has been tagged yet. The detail of each entry is in
[changes from upstream](docs/changes-from-upstream.md), which compares with
upstream `b38f9324`.

## [Unreleased]

### Added

- Tools to check the engine: a history-independence test, a cross-platform
  determinism hash, instruction and cycle benchmarks and allocation tests. They are off
  by default and add nothing to the library.
- A [comparison with Taffy](docs/reference/benchmark.md#against-taffy) in
  accuracy, work, memory and size, and the
  [study](docs/spikes/2026-12-23-against-taffy.md) of its first results.
- An optional depth axis for C and C++, experimental: depth styles,
  `YGNodeCalculateLayout3D`, and the depth and z of each node
  ([depth](docs/reference/depth.md)). Trees that do not use it lay out as before.
- `YGNodeSetMeasureFunc3D` measures a leaf in width, height and depth. It is
  offered the depth around it, so a 3D model can shrink to fit a shallow window
  while the row around it adapts
  ([depth limits](docs/reference/depth.md#depth-limits-and-3d-leaves)).
- `width`, `height` and `flex-basis` honour
  [`max-content`](docs/reference/max-content.md)
  ([react/yoga#2228](https://github.com/react/yoga/pull/2228)). A minimum or
  maximum of `max-content` on its own still changes nothing.
- The calls that may run at once on several threads, on trees that share nodes,
  are [listed](docs/reference/threads.md) and checked with ThreadSanitizer.

### Changed

- A [flex basis](docs/reference/percentage-flex-basis.md) comes from the size the
  container is laid out for. In a column sized to fit its content, a percentage
  basis and `flex: <number>` take the item's content, not its `height`, as
  browsers do. The erratum `FlexBasisKeptBetweenPasses` restores the old rules.
- In C++, the public C enums have the type `int`. The binary interface is the
  same.
- Under web defaults, `flex` without a basis uses `0%`, as CSS does, so items
  no longer start at the width of their content. The erratum
  `FlexShorthandAutoBasisUnderWebDefaults` restores `auto`.
- Pixel rounding works from unrounded absolute edges, so boxes that touch stay
  touching. A rounding pass can call the clone callback, and sets the
  new-layout flag on the nodes it changes. The erratum
  `PixelGridRoundingFeedsLayout` restores the old results.
- An out-of-range child or grid track index is a fatal error
  ([react/yoga#1971](https://github.com/react/yoga/pull/1971),
  [react/yoga#1973](https://github.com/react/yoga/pull/1973)).
- The library's build turns floating-point contraction off itself, so an app
  gets the same layout bits on arm64 and x86-64 without passing a flag.

### Fixed

- A width, height or flex basis cleared with `YGUndefined` is `auto` again, as on
  a new node, and reads back as `auto`. Grid and grid lanes took a cleared width
  or height for a stated size, so an item lost its automatic minimum size.
- In a flex container, [`start` and `end`](docs/reference/layout-algorithm.md#start-and-end)
  align to the edges of the writing mode, as browsers do. `justify-content` and
  `align-content` did nothing with them, and an item aligned by `start` went to
  the end of its line. The erratum `LegacyFlexLines` restores the old results.
- With `FlexFromClampedFlexBasis` off, a box around a centred or end-justified
  line of a set height, with an item held by its minimum or maximum, no longer
  comes out too narrow, down to 0 wide.
- An absolute child of a `static` parent no longer moves when a tree is laid out
  again at another size. It could be placed in the size of the last measurement
  of its parent instead of the size its parent has.
- A line whose growing items all reach a limit at once gives the space left to
  the items held at a minimum, as browsers do, not an infinite or huge size,
  and an item with a far smaller factor left beside them no longer gets a
  negative or arbitrary share.
- A grid's `flex-direction` and `flex-wrap` no longer change its min-content
  width or the width it takes as an item of a row, which browsers take from its
  columns. A grid with several columns and rows is still taken for one column in
  its min-content width.
- Grid lanes without their experimental feature lay out exactly as a flex
  container, also in the height a percentage resolves against and in
  `align-self: baseline`.
- A percentage padding or margin inside a box whose min-content width is being
  found counts as zero in it, as in browsers. It changes the automatic minimum
  size, a fit-content row wider than its space and, with `WebFlexBasis`, a
  wrapping row sized to fit, in every errata mode, `Classic` included.
- A layout after another no longer differs from a new tree through a min-content
  width: after a change of the owner width, and where a percentage leaves a
  width that is float residue.
- An item of a grid, or of grid lanes with their experimental feature on, with
  its own height and a flex basis keeps a definite height, so percentages in it
  resolve as in browsers. Before, it was taken for an item of a column, and a
  live tree could differ from a new one.
- A stretched border-box item with an aspect ratio keeps its size when it has a
  margin on the side that the ratio gives.
- An aspect ratio that gives a size past the float range is bounded by the
  maximum size or ignored, not turned into NaN, infinity or a size of 0. The
  erratum `FlexAspectRatioTransferDropsSizes`, part of `Classic`, keeps both old
  results.
- Setting another measure function, or none, on a node that was laid out shows in
  the next layout, in C and in the Java and JavaScript bindings. Before, the node
  kept the size the old function gave.
- A change to a configuration shows in the next layout, wherever its nodes are.
  Before, a tree could keep the old result after `YGConfigSetErrata`,
  `YGConfigSetPointScaleFactor`, `YGConfigSetExperimentalFeatureEnabled` or
  `YGConfigSetUseWebDefaults` on the configuration of a node below a node with
  another one, and after `YGNodeSetConfig` with a configuration equal to a
  changed one. A point scale set to 0 that way now leaves unrounded values,
  not those rounded at the old scale.
- `YGNodeCalculateLayout` on a node that has a parent gives it the size a new
  tree would, rounded, and the next layout of the root lays it out again. Before,
  a second call could give it an unrounded or outdated size, and the root kept
  what the call had written.
- A relayout no longer reuses a flex basis from an earlier layout, so a resized
  tree matches a fresh one.
- A minimum size above the maximum size is the size, as in CSS. Before, the
  result depended on the path the layout took. The
  `MaxDimensionOverridesMinDimension` erratum, part of `Classic`, keeps the old
  behaviour.
- Grid and grid lanes place their items by `order`, as browsers do. The
  `GridIgnoresOrder` erratum keeps document order.
- A grid item no longer keeps `right` and `bottom` from an earlier flex layout
  of its container.
- A child replaced by `YGNodeSwapChild` no longer points at its old parent, which
  used freed memory once that parent was gone. Its results are reset, as after
  `YGNodeRemoveChild`.
- `YGNodeSetChildren` on a clone no longer resets the children it drops, which
  the source still holds. Before, they read NaN, also after the source was laid
  out again. A dropped child that another node owns keeps that owner, so
  `YGNodeInsertChild` refuses it.
- `YGNodeSetChildren` takes time linear in its lists. It searched the new list
  for each old child: 188 million instructions for the same 10,000 children, now
  0.59 million. A list that names a node twice is now a fatal error.
- `YGNodeSetChildren` keeps the parent's cache when the new list is the old one,
  or clean clones of it made since the last layout. Before, it always marked the
  parent dirty. A child it drops is now dirty, as after `YGNodeRemoveChild`.
- In the Java binding, `swapChildAt` clears the owner of the child it replaces,
  and `removeChildAt` no longer clears an owner that is another node.
- Taking a shared node with `YGNodeSwapChild`, `YGNodeSetChildren` or
  `YGNodeInsertChild`, while another thread clones or lays out the tree that
  shares it, is no longer a data race. Only trees of nacar, which has a depth
  result on each node, had it.
- A copy put in place with `YGNodeSwapChild` dirties its new parent when
  `YGNodeSetAlwaysFormsContainingBlock` changed a node below it. Before, the
  parent could answer from its cache.
- A new child put in place with `YGNodeSwapChild` is laid out. Before, the parent
  could answer from its cache and leave the child without a size.
- A layout no longer ends the process when a child that a clone shares is set to
  `display: contents`, or when a child that another tree took is.
- The grid lines of an absolute child select a grid area as its containing
  block, as in browsers: insets, percentages and alignment are measured against
  the area ([grid](docs/reference/grid.md#absolute-children)). The
  `GridAbsoluteLegacyStaticPosition`
  [erratum](docs/reference/errata.md) ignores the lines, as before.
- A grid or grid lanes without items has no implicit track: one sized to its
  content with `grid-auto-columns: 20px` was 20 wide and is now 0, as in
  browsers. The same erratum keeps the old size.
- An absolute child of a grid is where browsers put it: `flex-direction` and
  `flex-wrap` of the grid no longer move it, and a static grid places it in its
  content box. The `GridAbsoluteLegacyStaticPosition`
  [erratum](docs/reference/errata.md) keeps the old position. It also no longer
  keeps edges from an earlier right-to-left or flex layout. One of those values
  grew with every pass, under `Classic` too.
- A node changed under a `display: none` parent is laid out again when it is
  shown, and a child inserted there no longer gets a NaN size.
- A cached or cloned subtree is rounded like a new tree, and a node type change
  is applied by the next layout.
- An app built with `-ffast-math` gets the right layout. Before, GCC built a
  library that gave NaN sizes.
- Taking the complement of an errata flag is no longer undefined behaviour in
  C++.
- Reported percentage margins and paddings no longer keep values from an earlier
  layout or from a measurement. A measure or baseline callback that reads its
  node's margin, border or padding now gets the value of the call that runs it.
- Without the `ContentSizedPercentWidthUnresolved` erratum, percentage flex
  bases follow the current size of the container
  ([react/yoga#2188](https://github.com/react/yoga/pull/2188)).
- Grid lanes items align in the stacking axis
  ([react/yoga#2136](https://github.com/react/yoga/pull/2136)).
- Measured text nodes no longer grow by a pixel on relayout
  ([react/yoga#2054](https://github.com/react/yoga/pull/2054)).
- Flex lines no longer report overflow caused by float rounding
  ([react/yoga#2200](https://github.com/react/yoga/pull/2200)).
- A flex item's percentage minimum or maximum follows a resize of the owner it
  reads ([cache](docs/reference/measurement-cache.md)).
- Text whose width a minimum or maximum moved no longer keeps the height of
  another width.
- A container no longer reuses a layout made for a size within 0.0001 of the one
  asked for.
- `Start` and `End` auto margins now follow the item's own `direction`, as in
  browsers, also when mixed with `Left` or `Right`. `YGErrataClassic` keeps the
  old result.
- A container whose direction differs from its owner's, with an auto margin on
  an item, no longer gets infinite or NaN sizes or stops with an assertion, in
  every errata setting.
- A node with a measure function no longer reuses a cached result for another
  available size or owner size, so a live tree no longer keeps the size of a
  text measured at a slightly different width. The erratum `CacheReusesNearbySizes`, part of
  `Classic`, restores the old reuse.
- `YGNodeLayoutGetHadOverflow` answers the same after a relayout as on a new
  tree. It could keep the answer of an earlier layout, or of a pass that only
  measured.
- A container now always reports the overflow of its items, grid lanes included.
  Some trees that said `false` now say `true`. A few that said `true` although
  nothing overflows now say `false`. No box changes, and `YGErrataClassic` does
  not bring the old answers back ([overflow](docs/reference/had-overflow.md)).
- `YGNodeFreeRecursive` no longer reads freed memory when a list holds the same
  child twice.

### Performance

- A flexed line where no minimum or maximum changes an item's size no longer
  resolves those limits over and over. With `FlexFromClampedFlexBasis` off such
  layouts run up to 41% fewer instructions, and with the default errata up to
  15% fewer ([decision](docs/decisions/0048-flex-line-limits.md)).
- A layout no longer searches a whole tree of `position: static` nodes for
  absolute boxes. After one size changes in a static tree of 4,993 nodes, the
  next layout takes 107,000 instructions instead of 954,000. A layout also calls
  the clone function less: it no longer copies shared children that it only
  searched ([decision](docs/decisions/0049-absolute-search.md)).
- A grid takes time linear in its items for nearly every kind of placement, where
  it took the square, or the cube with `dense` packing
  ([decision](docs/decisions/0046-grid-placement-search.md)). A layout of 1,000
  items runs 64% fewer instructions, and a `dense` one 1,187 million down to 4.7.
- A grid with hundreds of columns, and `dense` packing where every item needs more
  than one cell, no longer cost more for each item the more items there are
  ([decision](docs/decisions/0050-grid-areas-within-reach.md)). A table
  of 365 columns runs half the instructions.
- Grid lanes no longer take time and memory that grow with the items times the
  tracks ([decision](docs/decisions/0051-lanes-covered-items.md)). A first
  layout of 1,000 items in 12 `1fr` tracks runs 72% fewer instructions.
- `YGNodeSwapChild`, `YGNodeFreeRecursive`, the removal of the last child and a
  grid item placed by the name of an area (up to 512 areas) no longer cost more
  the more siblings or areas there are. The count of children that crosses a
  `display: contents` box no longer allocates at each step
  ([decision](docs/decisions/0047-cost-per-child.md)).
- Layouts with flexbox run 1% to 3% fewer instructions, because an event that
  nobody listens to is no longer a call.
- Flex layout runs about 2 % fewer instructions with GCC and 5 % fewer with
  Clang, and no longer changes speed when code is added to an unrelated path.
  The library's code is about 10 % larger with GCC and 3 % with Clang.
- Flex and grid layout run about 2 % fewer instructions with GCC and 1 % fewer
  with Clang, for 3 % more library code with GCC.
- Setting the point scale factor of a configuration that no layout has read, as
  React Native does for each node it clones, no longer makes every tree round
  all its nodes again.
- Pixel rounding visits only what can have changed, not the whole tree. After one
  leaf changes it visits the leaf's path and the siblings along it, and rows that
  move by whole pixels are not visited. A relayout of a large tree with one
  change takes down to a fifth of the instructions.
- A relayout no longer allocates for flex lines of up to 16 items.
- A layout no longer allocates for up to 16 children out of `order`, and
  walking children no longer allocates with MSVC's debug standard library.
- Flex layout runs fewer instructions. The library is a few kilobytes larger.
- Layout runs about 3% fewer instructions, because width, height and their limits
  are now resolved when a style is written. Each `Style` is 16 bytes larger;
  `Node` is unchanged.
- A full layout takes 2% to 5% less time, because the functions that turn a flex
  direction into an edge no longer hold an error branch that cannot run.
- A node is 24 bytes smaller: 664 bytes on 64-bit with GCC and Clang. A node
  that sets a baseline, dirtied or min-content callback, or a min-content size,
  allocates a 32-byte block for them.
