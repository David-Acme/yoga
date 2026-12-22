# 0010. Keep processed dimensions in Style

Status: Accepted, 2026-12-21 (auditor).

## Context

Layout used to compute the [processed dimensions](../reference/style.md) of
every node it visited, in every layout, and it read the same style values many
times. The result depends only on the width, height, min and max of the style,
so it can be kept and updated when they change.

The risk is a write that skips the update. `Node::style()` hands out a mutable
`Style`, and in Release a stale value is used without any check. React Native
writes through it in place: `YogaLayoutableShadowNode::layoutTree` sets
[min and max on the root](https://github.com/react/react-native/blob/c8657fd21a3c151c58e46a48d58375eca589d3e1/packages/react-native/ReactCommon/react/renderer/components/view/YogaLayoutableShadowNode.cpp#L783-L800)
before it calculates the layout.

## Options considered

The figures are in the [study](../spikes/2026-12-21-style-memo.md).

- **Compute in every layout.** Nothing can go stale and nothing is stored twice.
  Lost: about 3.4% more instructions on the benchmark. Reopen if the bytes in
  `Style` matter more than those instructions, or if hardware counters show no
  gain in cycles.
- **A memo in `Node`, one group per kind of value (v0).** It saved the most on
  nested trees. Lost: flat full layouts got 1.49% slower, and `Node` grew by 40
  bytes. Reopen if the flat-tree cost is found and removed, and a larger `Node`
  is accepted.
- **A memo in `Node` for dimensions only, filled on first read (v1, v2).** Lost
  to the [0.1% limit](../spikes/2026-12-21-style-memo.md#figures) per benchmark
  row: v1 on three flat rows, v2 on 27 rows. Reopen v1 if those three rows are
  accepted.
- **Update in `updateStyle` and `Node::setStyle` only.** As fast as the chosen
  design, and `Style` does not grow. Lost: a write through `Node::style()`,
  React Native's included, leaves the old value. Reopen only if `Node` stops
  handing out a mutable `Style`.
- **Mark the node on every `style()` access and recompute on the next read.**
  Lost: layout calls the mutable accessor on every visit, so it cost 10.4% more
  instructions. Reopen if layout stops using that accessor.

## Decision

`Style` keeps the processed dimensions, and its three dimension, min and max
setters update them. No other code can write those values, so no path can skip
the update.

## Consequences

- `sizeof(Style)` grows from 160 to 176 bytes with GCC and Clang. The limit in
  `tests/StyleTest.cpp` moves to 176.
- `sizeof(yoga::Node)` stays at 688 bytes, because the 16 bytes moved out of
  `Node`. `sizeof(LayoutResults)` stays at 396 bytes.
- A `Style` held outside a `Node` costs 16 bytes more. React Native keeps one
  by value in `YogaStylableProps`, so each view props object grows by 16 bytes.
- Every dimension, min or max write now recomputes one axis.
- `Node::getProcessedDimension` is current without a layout pass.
- `Node::processDimensions` is gone from the C++ header.
- Layout results do not change.

## Confirmation

- `tests/ProcessedDimensionsTest.cpp`: each write path, plus random writes,
  checked against a fresh computation without a layout pass.
- `tests/StyleMemoTest.cpp`: after each kind of change, a live tree matches a
  fresh one.
- `tests/NodeSizeTest.cpp` and `tests/StyleTest.cpp`: the sizes.
- Debug builds assert in layout that the stored values match the style.
- The gates: the full test suites, unchanged determinism hashes, identical
  oracle output for every seed, and no benchmark row above +0.1%.

## Sources

- `0371283b` (update in the setters), `4751f9a9` (the value moves to `Style`).
