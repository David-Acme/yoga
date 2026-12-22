# 0015. Lay out depth after the 2D layout, and leave the 2D tree alone

Status: Accepted, 2026-12-21 (auditor).

## Context

nacar places 3D content among ordinary layout. The
[plan](../plans/2026-12-21-depth-axis.md) adds an optional axis in parts; parts 1
and 2 are the depth style and the depth, padding, insets and alignment of each
node. A tree that does not use depth must pay nothing, live layout must equal a
fresh one, and part 3 will send depth limits from the root down before the 2D
layout. The rules are in the [reference](../reference/depth.md).

## Options considered

### What a depth edit makes dirty

Measured as the instructions of the 2D half of a layout after one depth edit
(GCC, then Clang):

| Tree                           | Nothing dirty | Node marked dirty       |
| ------------------------------ | ------------- | ----------------------- |
| 2,101 nodes, fixed size leaves | 844, 952      | 1,073,292 and 1,062,436 |
| 2,101 nodes, measured leaves   | 844, 952      | 792,655 and 822,806     |
| Chain of 30 levels, 61 nodes   | 844, 952      | 1,426,015 and 1,769,342 |

- **Nothing in 2D (chosen).** No 2D result reads a depth style.
- **Mark the node dirty.** Lost: it throws away 2D caches that stay right.
  Reopen if part 3 or 4 makes a 2D result depend on a depth style; then only
  those edits need it.

### Where the depth data lives

- **A record on each node with a depth style and on its ancestors (chosen).** A
  layout finds them from the root without visiting the rest, and the record is
  also the mark "depth below". It is allocated by style and tree calls.
- **A record on nodes with a depth style only.** Lost: the layout would have to
  visit the whole tree to find them. Reopen if the records of the ancestors cost
  memory that matters.
- **Fields in `Node` or `LayoutResults`.** Lost: every node would pay. Reopen if
  most trees use depth.

### The results of a node without a record

- **Derive them from the parent's record when read (chosen).** `LayoutResults`
  keeps three bits that say where they come from, set only by a layout, so a
  style change alters no getter. The parent's record keeps the padding and
  alignment it resolved.
- **Give every child of a record a record.** Lost: flat siblings of 3D content
  would each cost 128 bytes, or a layout would allocate. Reopen if reading z
  shows in a profile.
- **Store depth and z in `LayoutResults`.** Lost: 8 bytes on every node. Reopen
  if `LayoutResults` gets 8 free bytes.

A node that gets another parent, or is replaced by `YGNodeSwapChild`, would
derive from a parent that did not lay it out, or through an owner pointer to a
freed node.

- **Read 0 until laid out again (chosen).**
- **Keep the last results, as 2D does, by giving the node a record at that
  moment.** Lost: tree calls would allocate, also for the children of
  `display: contents` boxes, to keep the results of nodes that are about to be
  laid out again or dropped. Reopen if a host reads depth from such nodes.

### Percentage padding

- **Against the containing depth (chosen).** 0 where that is not definite.
- **Against the parent's content width, as vertical padding in CSS.** Lost: part
  3 works out the depth limit of a container less its padding from the root
  down, before any width is known, so it would be circular. It would also let a
  2D change move depth results. Reopen if part 3 gets its limits another way.

### The root

- **A root with auto depth takes a definite `availableDepth`, always (chosen).**
  A flat root gets a record the first time, so one layout can allocate.
  [Decision 0007](0007-no-allocations-per-layout.md) says laying out a built
  tree allocates nothing; this is one exception, once in the life of a root.
- **Only when the tree has a depth style.** Lost: the root's depth then depends
  on whether such a node ever existed, which breaks live equals fresh. Reopen
  never.

### When depth is computed

- **Both passes on every 3D layout, no depth cache and no depth dirty bit
  (chosen).** It visits records and their children only, and cannot be stale.
- **Cache and dirty bits for depth.** Lost: more state that can go wrong, for a
  cost no one has measured as a problem. Reopen with part 3, if a 3D measure
  function makes a leaf expensive, or if the pass shows in a profile.

### Left out

- **`YGNodeGetHasNewDepthLayout`.** Reopen when a host needs to know which nodes
  to redraw.
- **Depth inside `YGNodeCalculateLayout`.** Lost: it has no `availableDepth`, and
  2D callers would pay a check. Reopen if the two calls are often confused.

## Decision

- `YGNodeCalculateLayout3D` runs the 2D layout unchanged, then one pass from the
  leaves up and one from the root down over the records.
- Depth is computed from depth styles and `availableDepth` alone. No 2D result
  enters.
- Percentages of depth, padding, minimum, maximum and insets resolve against the
  containing depth; absolute nodes use their containing block.
- The minimum wins over the maximum, as in
  [CSS](https://www.w3.org/TR/CSS2/visudet.html#min-max-heights).
- Items are aligned back by default, so flat content stays at z = 0.
- `YGNodeCopyStyle` copies the depth style and never a result.

## Consequences

- A tree without depth keeps the sizes of `Node`, `LayoutResults` and `Style` and
  the code of `YGNodeCalculateLayout`. A node that already has a block of rarely
  used data asks for 8 more bytes in it; glibc gives 32 and 40 bytes the same
  chunk.
- A node with a record costs up to two allocations and 128 bytes. Records stay
  until the node is reset or freed.
- `YGNodeIsDirty` says nothing about depth: a host calls
  `YGNodeCalculateLayout3D` after every change.
- `YGNodeCalculateLayout` after a 3D layout leaves depth results that may no
  longer match the tree.
- Reading the results of a node without a record computes them.
- A 3D layout takes copies of the shared children of nodes with a record, also
  where the 2D layout answered from its cache.
- After `YGNodeSwapChild`, the replaced node still has its old owner, as upstream
  has it. Once that owner is freed, setting a style on the node or freeing it
  uses freed memory, and so does a 3D layout of it with an `availableDepth`. This
  record does not change that.
- The custom alignment guides of visionOS have no equivalent.

## Confirmation

- `tests/YGNodeDepthStyleTest.cpp`: setters, getters, copy, clone, records and
  allocations.
- `tests/YGNodeDepthLayoutTest.cpp`: each rule, ownership, lifetime, no NaN, no
  allocation, and two examples from
  [WWDC25 session 273](https://developer.apple.com/videos/play/wwdc2025/273/)
  written by hand.
- `tests/YGNodeDepthSolverTest.cpp`: random trees and edits against a slow second
  solver of the depth rules and against a fresh tree, and the 2D results against
  the same tree laid out in 2D, also with every depth at zero.
- The [oracle](../../oracle/README.md) with `--depth`, and its `DepthPass` test.
- The depth hash of the [determinism program](../../determinism/README.md), the
  same on every platform that CI builds.
- The gates for trees without depth: unchanged determinism hashes, identical
  oracle output and no benchmark row above +0.1%.

## Sources

- The [plan](../plans/2026-12-21-depth-axis.md) and its
  [study](../spikes/2026-12-21-depth-axis.md).
- [CSS 2, minimum and maximum heights](https://www.w3.org/TR/CSS2/visudet.html#min-max-heights).
- [WWDC25 session 273](https://developer.apple.com/videos/play/wwdc2025/273/);
  the fixtures follow this
  [write-up of it](https://gaprot.jp/2025/09/12/visionos-26-spatial-layout/), and
  their sizes are our own.
