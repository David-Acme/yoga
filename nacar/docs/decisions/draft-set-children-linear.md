# Draft. A child list is set in linear time and names each node once

Status: Proposed, 2026-12-22.

## Context

`YGNodeSetChildren` looked for each old child in the new list, as upstream does:
188 million instructions for the same list of 10,000 children. Nothing checked
that a list named a node once, and freeing a child listed twice left the second
entry pointing at freed memory. This supersedes those two consequences of
[0037](0037-set-children.md) and its postponed assert. The rest of 0037 holds.

Only a child that the node owns is ever reset, so only those have to be found in
the new list, and a call on a node may write them.

## Decision

The call marks the owned children that the new list keeps, walks the old list
once to drop the owned ones without a mark, and the new list once to take the
rest and remove the marks. The mark is the node's own address with its low bit
set, in the child's `owner_`. From the first mark to the last nothing allocates,
throws or calls the caller back.

A node listed twice is a fatal error. It is raised after the list is set with
each node once, so a caller that catches it holds a valid tree.

## Consequences

- With GCC -O3 the same list costs 620,467 instructions for 10,000 children and
  917 for 10, against 188 million and 1,909. All replaced: 2.8 million against
  378 million.
- Building a list on a node without children costs more from about 100 children
  on: 4,905 against 3,924 instructions for 100, 772 against 890 for 10. It is
  the marking walk and the test that tells a repeat from a new child.
- A list with a repeat, accepted before, now ends the process without C++
  exceptions.
- While the call runs, the owner of a child it keeps reads as no node. Another
  thread may not use a node while its owner writes it
  ([threads](../reference/threads.md)).
- `Node::setChildren`, the C++ setter that React Native calls, is unchanged: it
  copies the list and counts its `display: contents` children. It sets no owner
  and checks for no repeat.

## Options considered

- **Keep the search.** Lost: the cost grows with the square of the children.
- **One cursor over both lists and a sorted copy of the rest.** It writes no
  mark. Lost: it allocates and sorts for a reordered or replaced list, and finds
  a repeat only with more work. Reopen if a mark ever proves unsafe.
- **The child's own address as the mark.** Lost: a thread that takes the child
  while its owner sets the list again would read its own kind of mark, keep the
  child as its own and not record that two trees share it.
- **Mark every child of the new list.** It finds every repeat before anything
  changes. Lost: it writes nodes that other nodes own, and another thread that
  takes the same node could read the mark.
- **Skip the marking walk when the node has no children.** Lost: a child that the
  C++ `Node::setChildren` removed still names the node as its owner, and would be
  reported as listed twice, or need a search that is quadratic again.

## Confirmation

`tests/YGNodeSetChildrenTest.cpp`, and
`set_children_reorders_the_children_it_took` in
`tests/YGSharedTreeThreadsTest.cpp`, which CI runs under ThreadSanitizer. The
figures are one call each, counted with callgrind.

## Sources

- `yoga/YGNode.cpp`.
