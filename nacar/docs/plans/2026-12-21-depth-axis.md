# Plan: an optional depth axis

Status: Accepted, 2026-12-21 (auditor). Base: `9aa20044` on `integrate`.

## Goal

Let a user interface mix 3D content with ordinary layout: a model that shrinks to
fit a shallow window while the row around it adapts, labels in front of a scene,
layers with even spacing in depth. A tree that does not use depth pays nothing:
no larger node, no added instruction in layout, the same results.

The [study](../spikes/2026-12-21-depth-axis.md) has the evidence: what other
frameworks do, the algorithm, the prototypes and what is not confirmed.

## Design in short

1. Depth limits go down from the root before the 2D layout. In a row, a column
   or a grid, every child gets its container's limit less padding.
2. The 2D layout runs as it does today. A leaf with a 3D measure function reads
   its depth limit from its own record.
3. Depth sizes go up and z positions go down, after the 2D layout.
4. A container that lays its children out along z looks like a leaf with a
   measure function to the 2D layout.

A separate entry point, `YGNodeCalculateLayout3D`, runs the depth passes.
`YGNodeCalculateLayout` keeps its code.

## Data

`Node` gets one pointer to a block of rarely used data, allocated on first use.
The block holds the depth record and the callbacks and values that few nodes
set: the baseline, dirtied and min-content callbacks and the min-content sizes.
The common node becomes smaller. This is also the first part of the "smaller
nodes" step of the [layout core refactor](2026-12-21-layout-core-refactor.md).

A side table indexed from the node was the other option. It lost because one
table would be shared by trees that live on different threads. Reopen it if the
pointer shows a cost that the table would not have.

## Parts

| #   | Part                                                   | State                                                                                                              |
| --- | ------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------ |
| 0   | The block for rarely used data                         | Done                                                                                                               |
| 1   | Depth record, style setters and getters                | Done                                                                                                               |
| 2   | Depth size, padding, insets and alignment              | Done                                                                                                               |
| 3   | Depth limits and the 3D measure function               | After the rounded cache comparison is fixed: it is the likely cause of the extra history differences the study saw |
| 4   | Containers along z: grow, shrink and gap               | After 3                                                                                                            |
| 5   | A rotated box that changes layout, quarter turns first | After 4                                                                                                            |

Matrices of drawn transforms, projection, hit testing, the paint order and the
curved row belong to nacar's scene, not to the engine.

## How a part is accepted

- For a tree without depth: `sizeof(Node)` not larger, unchanged determinism
  hashes and oracle output, and no benchmark row slower.
- With depth: the history oracle covers depth edits and compares depth and z. A
  slow and direct solver of the depth axis, in the tests only, gives the same
  numbers on small random trees, and x and y equal those of a 2D layout. A
  container along z gives the same numbers as a row with x and z exchanged, which
  links it to results checked against browsers.
- No NaN for zero, negative, infinite or undefined limits, and no allocation
  during a layout.
- A decision record, reference pages, a guide with one worked example, and the
  changelog.
