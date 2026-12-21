# 0007. No allocation in a layout

Status: Accepted, 2026-12-17 (the [performance plan](../spikes/2026-12-17-perf-plan.md)
states nacar's budget; merges `9acfb3a0` and `1d467184`).

## Context

A UI framework lays out during a frame. nacar's budget is zero allocations per
frame. At the start, every flex line of every container allocated, which is also
react/yoga#2232.

## Decision

Laying out a built tree allocates nothing. Working storage belongs to the call,
not to the node, unless measurements show the node is cheaper.

## Consequences

- Met for nested, text and single-line containers of up to 16 items.
- Not met yet for: a flex line of more than 16 items (one buffer per flex pass),
  a grid relayout, and children reordered by `order`
  ([memory baseline](../spikes/2026-12-17-memory-baseline.md#item-0-flex-line-items-commit-71bb0cbc)).
  The open items are in [plans](../plans/2026-12-21-roadmap.md).

## Options considered

- **A list kept in each node.** It adds 24 bytes per node and keeps capacity per
  container. Lost to a per-pass buffer
  ([Phase B plan](../spikes/2026-12-17-memory-baseline.md#phase-b-plan-ranked-item-0-done-the-rest-not-started)).
- **One buffer kept per tree.** It would keep 80 KB resident between layouts in
  the flat case. Lost.
- **Keep one allocation per line.** Lost against the budget.

Reopen: the per-node list, if a measurement shows it faster. The other two: not
recorded.

## Confirmation

`tests/YGAllocationTest.cpp` asserts exact counts, and the
[bench gate](0006-instruction-counts-as-the-performance-gate.md) fails on any
rise. The unmet cases are `DISABLED_` tests.

## Sources

- `f40ac538`, `71bb0cbc`, merge `1d467184`.
