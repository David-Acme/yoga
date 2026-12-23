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

Another thread may hold a marked child, through a clone that has not copied it,
and read its owner. `getOwner` and the copy of a node drop the bit, so every
reader finds the owner. Layout only asks whether a given node is the owner, or
whether there is one. `isOwnedBy` and `hasOwner` answer that from the stored
word: a mark equals no node and is not null, so the answer is that of the owner
for every node but the owner itself, on which no call may run meanwhile.

A node listed twice is a fatal error. It is raised after the list is set with
each node once, so a caller that catches it holds a valid tree.

## Consequences

- With GCC -O3 the same list costs 650,469 instructions for 10,000 children and
  949 for 10, against 188 million and 1,964. All replaced: 3.2 million against
  378 million.
- Building a list on a node without children costs more from about 100 children
  on: 5,207 against 3,926 instructions for 100, 804 against 892 for 10. It is
  the marking walk and the test that tells a repeat from a new child.
- `getOwner` costs one instruction more. No scenario of the
  [benchmark](../reference/benchmark.md) rises by 0.1 %; the largest rise is
  0.067 %, in `list-200-clone-leaf`.
- A list with a repeat, accepted before, now ends the process without C++
  exceptions.
- `Node::setChildren`, the C++ setter that React Native calls, is unchanged: it
  copies the list and counts its `display: contents` children. It sets no owner
  and checks for no repeat.

## Options considered

- **Keep the search.** Lost: the cost grows with the square of the children.
- **One cursor over both lists and a sorted copy of the rest.** It writes no
  mark. Lost: it allocates and sorts for a reordered or replaced list, which is
  no longer linear, and finds a repeat only with more work.
- **A mark that reads as no owner.** Built first. Lost: another thread holding
  the child read the mark from `YGNodeGetOwner` as a node.
- **Drop the bit in every read of the owner.** Lost: layout asks about ownership
  for each node, and 58 of 103 benchmark scenarios rose, by up to 0.46 %.
- **Drop it only in `YGNodeGetOwner` and `YGNodeGetParent`.** Lost:
  `Node::getOwner` is there for C++ callers too, and each walk up the owners
  would need a proof that it meets no other thread's mark.
- **The child's own address as the mark.** Lost: a thread that takes the child
  while its owner sets the list again would read its own kind of mark, keep the
  child as its own and not record that two trees share it.
- **A mark in a field of its own.** Lost: two calls that take one node would
  write the same field, and one could take the other's mark for its own.
- **Mark every child of the new list.** It finds every repeat before anything
  changes. Lost: it writes nodes that other nodes own, so two calls that hold one
  node would overwrite each other's marks.
- **Skip the marking walk when the node has no children.** Lost: a child that the
  C++ `Node::setChildren` removed still names the node as its owner, and would be
  reported as listed twice, or need a search that is quadratic again.

## Confirmation

`tests/YGNodeSetChildrenTest.cpp`, and in `tests/YGSharedTreeThreadsTest.cpp`,
which CI runs under ThreadSanitizer,
`set_children_reorders_the_children_it_took` and
`set_children_shows_a_reader_only_owners`. The figures are one call each,
counted with callgrind.

## Sources

- `yoga/YGNode.cpp`.
