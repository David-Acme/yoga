# Draft. What a clone sees of a shared child

Status: Proposed, 2026-12-22.

## Context

A clone and its original hold the same children. A node keeps the number of its
`display: contents` children, and only the owner of a child counted again when
the child's display changed. Any other holder laid out with the old number and
ended the process. The holder cannot be found from the child. The cached layout
of a clone has the same gap: nothing done to a shared child dirties the clone.

## Options considered

For the count:

- **Count again when a walk copies a child.** Lost: the holder can lose the
  child first, by `YGNodeRemoveChild`, by taking it over with `YGNodeSwapChild`,
  or by copying one child at a time under `display: none`, and the number stays
  wrong with nothing left to copy. Reopen if each of those counted again.
- **Count again on every walk.** Lost: every tree pays for each child. Reopen:
  no.
- **Mark the nodes that hold shared children, in the copy.** Lost: a tree whose
  child `YGNodeSetChildren` gave to another holds a shared child without being a
  copy, and marking it writes another tree. Reopen if taking an owned child
  becomes an error.
- **A global number of changes to or from `contents`, kept by each node at its
  last count.** Chosen.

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

A node counts its `display: contents` children again, before it lays out, when
any display has changed to or from `contents` since it last counted. A baseline
walk of a node that answers from its cache does not count again, so that it
matches the cached positions. A
change to a shared child does not dirty a clone. The rule for users is in the
[layout algorithm](../reference/layout-algorithm.md#clones-and-shared-children).

## Consequences

- A change to or from `contents` anywhere makes every node count once at its
  next layout.
- Each walk of a node reads one global number. Nodes do not grow: the count is
  now 32 bits.
- The global number wraps after 2^32 changes. A node not laid out for exactly
  that many would keep its old count.
- A clone that reuses a cached result does not show a later change to a shared
  child.

## Confirmation

`tests/YGCloneContentsTest.cpp`.
