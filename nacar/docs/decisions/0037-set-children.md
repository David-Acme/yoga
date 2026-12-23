# 0037. A new child list keeps the cache when it lays out as the old one

Status: Accepted, 2026-12-22 (auditor). [0044](0044-set-children-linear.md)
replaces the search in the new list and the assert left for later.

## Context

`YGNodeSetChildren` marked the node dirty even when the list was the one it had,
and left a dropped child clean with an empty layout.
[0018](0018-swap-child-and-the-cache.md) already decides when a child put in
place of another keeps the parent's cache.
React Native does not call this function: it calls the C++
[`Node::setChildren`](https://github.com/react/react-native/blob/83347d9dad0e9049beaa0ed77826832534af0bc2/packages/react-native/ReactCommon/react/renderer/components/view/YogaLayoutableShadowNode.cpp#L372).

## Decision

The node is marked dirty unless both lists have the same length and each new
child lays out as the old one at its index (`Node::laysOutAs`), which is the rule
of `YGNodeSwapChild`. A dropped child that the node owns is released as by
`YGNodeRemoveChild`.

## Consequences

- Setting the same clean list, or clones made since the last layout, costs no
  layout, and does not call the node's dirtied function. A caller that relied on
  this call to force a layout has to change a style or call `YGNodeMarkDirty` on
  a measured child.
- The comparison adds under 1% to the call itself: 1,917,558 to 1,934,554
  instructions for 1,000 children.
- The list must not hold a node twice, as before. Nothing checks it, and freeing
  such a child leaves the second entry pointing at freed memory.
- The call still looks for each old child in the new list, so its cost grows
  with the square of the number of children, as upstream.

## Options considered

- **Always mark the node, as upstream.** Lost: a tree cloned with this call lays
  out every node again, 8.26 against 1.32 million instructions for 2,101 nodes
  and one layout of the clone. Reopen if a caller needs the call to force a
  layout.
- **Assert that no node is twice in the list.** It turns a use after free into an
  immediate failure. Lost for now: without a mark on the node it needs a sort or
  a second square loop on every call. Reopen together with the square loop: a
  temporary mark on the children that stay removes it and finds repeats for
  free.
- **Assert that no child has another owner.** Lost: taking a child of another
  tree is what the call does for [shared trees](../reference/threads.md).

## Confirmation

`tests/YGNodeSetChildrenTest.cpp`. A test outside the repository edited random
trees through this call, with clones of whole trees and of parts, and compared
every result with a tree built afresh: 480,000 layouts, half with depths, where
this change and its base differ from the fresh tree in the same two layouts, by
less than 0.00002 points.

## Sources

- `yoga/YGNode.cpp`, and upstream's at
  [`b38f9324`](https://github.com/react/yoga/blob/b38f93241eed496eeceeec049f4f9da6c4b86a86/yoga/YGNode.cpp).
