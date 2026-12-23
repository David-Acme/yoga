# 0044. A child list is set in linear time and names each node once

Status: Accepted, 2026-12-22 (auditor).

## Context

`YGNodeSetChildren` looked for each old child in the new list, as upstream does:
188 million instructions for the same list of 10,000 children. Nothing checked
that a list named a node once, and freeing a child listed twice left the second
entry pointing at freed memory. This supersedes those two consequences of
[0037](0037-set-children.md) and its postponed assert. The rest of 0037 holds.

Only a child that the node owns is ever reset, so only those have to be found in
the new list, and a call on a node may write them.

## Decision

A list on a node without children, with children that nobody owns, is taken in
one walk: each child joins and gets its owner at once, so a second time in the
list shows as an owner. No mark is needed.

Every other list, and the rest of that one from the first child with an owner,
is walked from the start with marks. Each child is taken, joined unless the node
already owns it, and left marked. Then the old list is walked once to drop the
owned children without a mark, and `takeChildren` removes the marks in the walk
that counts the `display: contents` children. The mark is the node's own address
with its low bit set, in the child's `owner_`. From the first mark to the last
nothing allocates, throws or calls the caller back.

The owner alone cannot tell a repeat on a node without children: the C++
`Node::setChildren` removes children and leaves their owners.

Another thread may hold a marked child, through a clone that has not copied it,
and read its owner. `getOwner` and the copy of a node drop the bit, so every
reader finds the owner. Layout only asks whether a given node is the owner, or
whether there is one. `isOwnedBy` and `hasOwner` answer that from the stored
word: a mark equals no node and is not null, so the answer is that of the owner
for every node but the owner itself, on which no call may run meanwhile. A call
on another node that takes the same child writes over the mark. That changes
nothing in the list of either, unless one of them also names the child twice,
which it then misses.

A node listed twice is a fatal error. It is raised after the list is set with
each node once, so a caller that catches it holds a valid tree.

## Consequences

- Instructions for one call in a GCC release build, before and after:

  | List                  |            10 |             100 |               1,000 |            10,000 |
  | --------------------- | ------------: | --------------: | ------------------: | ----------------: |
  | New, on an empty node |     892 → 590 |   3,926 → 3,193 |     34,103 → 29,041 | 480,789 → 360,437 |
  | The same              |   1,964 → 883 |  26,210 → 5,422 |  1,939,542 → 52,173 |   188 M → 590,463 |
  | All replaced          | 5,491 → 4,246 | 70,741 → 31,377 | 4,064,555 → 303,916 |     378 M → 3.1 M |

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
- **Mark only the owned children that stay, in a walk of their own.** It writes
  no node that another node owns. Built first. Lost: the extra walk and the test
  that tells a repeat from a new child made a list on an empty node cost 5,207
  instructions for 100 children against 3,926.
- **Mark every child of every list.** One code path. Lost: 4,102 instructions
  for 100 children on an empty node and 38,050 for 1,000, still above the search.
- **Start without marks and add them at the first owned child.** One walk for
  every list. Lost: the two modes in one loop cost 4,905 instructions for 100
  children.
- **Skip the marks when the node has no children.** Lost: a child that the C++
  `Node::setChildren` removed still names the node as its owner, and would be
  reported as listed twice. The walk that stops at the first owner avoids that.
- **Remove all and insert one by one**, as `replaceChildren` does in
  [the DOM](https://dom.spec.whatwg.org/#dom-parentnode-replacechildren) and in
  [WebKit](https://github.com/WebKit/WebKit/blob/main/Source/WebCore/dom/ContainerNode.cpp)
  and
  [Blink](https://github.com/chromium/chromium/blob/main/third_party/blink/renderer/core/dom/container_node.cc).
  A node can be in one place only there, so a repeat moves it. Lost: a kept child
  would lose its cached layout, and a list here does not move a child away from
  a repeat.

## Confirmation

`tests/YGNodeSetChildrenTest.cpp`, and in `tests/YGSharedTreeThreadsTest.cpp`,
which CI runs under ThreadSanitizer,
`set_children_reorders_the_children_it_took` and
`set_children_shows_a_reader_only_owners`. The figures are one call each,
counted with callgrind.

## Sources

- `yoga/YGNode.cpp`, and `Node::takeChildren` in `yoga/node/Node.cpp`.
