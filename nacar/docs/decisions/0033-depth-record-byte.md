# 0033. The depth record of a node is an atomic byte of `Node`

Status: Accepted, 2026-12-22 (auditor).

## Context

A node without a depth style reads its depth from its owner, so a call that gives
a node a new owner resets the node's depth record. `YGNodeSwapChild`,
`YGNodeSetChildren` and `YGNodeInsertChild` do that to a node of a tree that
other threads clone and lay out, which copy the node. The record was a bit field
of `LayoutResults`, so the reset and the copy raced
([trees that share nodes, and threads](../reference/threads.md)).

## Options considered

1. Write the record only when it changes. Lost: in a tree with depth the value
   does change, so the race stays.
2. A relaxed atomic byte inside `LayoutResults`. Lost: the class is no longer
   copied as plain memory, and with Clang the twelve benchmark rows that lay out
   a clone ran 0.08% to 0.18% more instructions than `f1255c32`, nine of them
   over the limit of 0.1%. It would be reopened if the compiler copied the other
   members as one block.
3. A relaxed atomic byte of `Node`, in the padding beside its shared mark.
   Chosen.

## Decision

`Node` holds the depth record. `Node::setLayout` resets it, as assigning a new
`LayoutResults` did.

## Consequences

- `Node` stays 680 bytes and `LayoutResults` stays 412.
- A copy of a node loads and stores one byte more. On the rows that count a full
  layout and a layout of a clone with one changed leaf, the most is 0.08% more
  instructions, with GCC and with Clang.
- Code that replaces the results of a node calls `setLayout`; assigning through
  `getLayout()` would keep the old record.

## Confirmation

`tests/YGSharedTreeThreadsTest.cpp` under ThreadSanitizer, which CI runs.
`tests/NodeSizeTest.cpp` holds the sizes.

## Sources

- [The C++ memory model: data races](https://en.cppreference.com/w/cpp/language/memory_model.html#Threads_and_data_races)
