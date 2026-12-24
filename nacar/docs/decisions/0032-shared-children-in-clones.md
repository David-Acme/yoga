# 0032. What a clone sees of a shared child

Status: Accepted, 2026-12-22 (auditor).

## Context

A clone and its original hold the same children. A node keeps the number of its
`display: contents` children, and only the owner of a child counted again when
the child's display changed. Any other holder laid out with the old number and
ended the process. The holder cannot be found from the child. The cached layout
of a clone has the same gap: nothing done to a shared child dirties the clone.

The walks read the number only as a switch: at zero they take the children as
they are, else they read the display of each child. So a number that is too high
is safe and only slower, and one that is zero beside a `contents` child is not.

A clone, and a call that takes a child, may run while another thread reads the
source tree, so they must not write it.

## Options considered

For the count:

- **One global number of changes to or from `contents`, which each node
  compares with the one of its last count before it lays out.** Built and lost.
  A full layout of a flat tree took 12 more instructions per node; full layouts
  and root resizes of the benchmark rose 0.27% to 0.40%, 15 of 46 scenarios over
  the limit. The number was a static member written by an inline setter, which a
  C++ program linked to a Windows DLL would have had a copy of. Reopen if a
  change that no node is told of has to be seen.
- **A bit in the count of every node that may hold a child it does not own,
  set where sharing starts.** Built and lost. A copy and a taken child wrote the
  bit, so 49 of 67 scenarios were over the limit, the ones with a cloned path by
  1.5% to 5.2%. `YGNodeSwapChild` and `YGNodeSetChildren` on a clone wrote the
  node that owned the child, which another thread could be cloning
  (ThreadSanitizer). Reopen: no.
- **Count again on every walk.** Lost: every tree pays for each child. Reopen:
  no.
- **Start a copy at zero and count only what it copies.** Lost: a baseline walk
  reaches a clone that answers from its cache and has copied no child. It reads
  the count to see the `contents` children, so the baseline was wrong. Reopen if
  the walk no longer depends on the count.
- **An atomic count, for a layout that copies a child while another thread
  clones the node.** Lost, because the only thread that could see the write
  already races on the whole layout. A `std::atomic` count was also built: a
  full layout took 5 more instructions per node and 20 of 67 scenarios were over
  the limit. Reopen if the rest of a layout is made safe to clone beside.
- **Count a shared child where it becomes the node's own.** Chosen. A node has
  to copy a child before it lays it out, so the copy is where it learns what the
  child now is, in a branch that only `contents` children take. Three things make
  the count hold until then: a child that a node does not own is never taken from
  its count; the other ways a child changes owner count it; and a pass whose
  copies change its number of layout children starts again.

For the cached layout of a clone:

- **Look for a dirty shared child before reusing a result.** Lost: the look has
  to go through the whole cloned subtree, on every reuse of a clone, and it
  finds nothing once the original's layout has cleaned the child. Reopen if a
  user has to change shared nodes.
- **Copy the whole tree on clone.** Lost: a clone is used to share the unchanged
  subtrees and their results. Reopen: no.
- **Keep the cache and state the rule.** Chosen. A shared child also has one set
  of results for both trees, so a clone is not independent of the original even
  when nothing changes.

## Decision

A node counts a shared child when the child becomes its own. A change to a
shared child does not dirty a clone. The rule for users is in the
[layout algorithm](../reference/layout-algorithm.md#clones-and-shared-children).

## Consequences

- No new state: `Node` keeps its size, and there is no shared or global state.
- The count adds no write to the source tree from a clone or from a call that
  takes a child.
- A count can stay above the number of `contents` children until the node counts
  again. Its walks are slower and its results are the same.
- A result that depends on a `contents` child cannot use the count alone
  (`Node::holdsContentsChild`).
- A pass that starts again is counted twice in the layout marker data.
- A clone that reuses a cached result does not show a later change to a shared
  child.

## Confirmation

`tests/YGCloneContentsTest.cpp`. ThreadSanitizer, with one thread that lays out
clones of a tree while another clones it and takes its children, with and
without a shared `contents` child, reports no pair of accesses that the base
does not.
