# 0011. Keep rarely used node data in a block of its own

Status: Accepted, 2026-12-21 (auditor).

## Context

Every node carried the baseline, dirtied and min-content callbacks and the two
min-content sizes: 32 bytes that few nodes set. nacar sets none of them. The
[depth axis](../plans/2026-12-21-depth-axis.md#data) also needs a place for a
record that most nodes do not have, and `Node` should not grow for it.

## Options considered

- **Leave them in `Node`.** No extra null check and no extra allocation. Lost: a
  node pays 24 bytes more than with a pointer, and depth would add 8. Reopen if
  the block shows a cost in instructions, cycles or memory that matters.
- **A side table indexed from the node.** Lost: one table would be shared by
  trees that live on different threads. Reopen if the pointer shows a cost that
  the table would not have.
- **Move the measure function and the context too.** Lost: every text leaf sets
  them, so each would pay an allocation, and layout would read the measure
  function through a pointer. Reopen if text leaves stop setting them.
- **Move fields out of `LayoutResults`.** Lost: layout reads each of them.
  Reopen if one stops being read for most nodes.
- **Free the block when every value returns to its default.** Lost: a node that
  sets and clears a value would allocate each time. Reopen if the bytes of such
  nodes matter.

## Decision

`Node` holds one pointer to `NodeRareData`, allocated when a value other than
the default is first set. The pointer owns the block: a copy of a node copies it
and a move takes it. [Node storage](../reference/node-storage.md) says how it
behaves.

## Consequences

- `Node` is 664 bytes instead of 688 (GCC and Clang, 64-bit). With glibc the
  allocation of a node goes from 704 to 672 bytes.
- A node that sets any of these values pays a 32-byte block and one allocation:
  696 requested bytes instead of 688, or 720 instead of 704 with glibc. A
  framework that gives every text leaf a baseline callback pays this on every
  text leaf.
- Against `5c672834`, no benchmark row rises by more than 0.041% with GCC or
  0.021% with Clang. The largest GCC rise is about one instruction for each item
  of a flat column, from register allocation in the second flex pass: no moved
  value is read there.
- Cycles on hardware, at the merge, over eight function orders: +0.3% to +1.4%,
  each row within two standard errors or close to it. The same library compared
  with itself gave +0.1% to +0.8%, so no change is shown.
- In a cache simulation of four full layouts, first level data misses fall by 5%
  to 10% and last level misses by 5% to 12%.
- Setting one of these values can now allocate, so
  `Node::setMinContentWidth` and `setMinContentHeight` are no longer
  `noexcept`.
- A moved-from `Node` (C++) no longer keeps these values. The C API cannot move a
  node.
- Layout results do not change.

## Confirmation

- `tests/YGNodeRareDataTest.cpp`: clone, move, reset, style copy, shared
  children and removal, and which node each callback gets.
- `tests/YGAllocationTest.cpp`: when the block is allocated, copied and freed.
- `tests/NodeSizeTest.cpp`: the sizes.
- The gates: the full test suites, unchanged determinism hashes, identical
  oracle output for every seed, and no benchmark row above +0.1%.

## Sources

- The [plan](../plans/2026-12-21-depth-axis.md) and its
  [study](../spikes/2026-12-21-depth-axis.md#62-data-layout).
