# Trees that share nodes, and threads

Which calls may run at the same time on trees that share nodes. Yoga has no
locks. The code is in `yoga/YGNode.cpp` and `yoga/node/Node.h`.

## Shared trees

`YGNodeClone` gives a node that holds the same children as its source, so two
trees hold the same nodes. Below, the **source** is a tree that no thread writes
any more: no layout, no setter, no change of its children, no free and no reset.
Every other tree is a thread's own.

## What may run at once

Any number of threads may, each with trees of its own:

| Call                                                                                   | On                                          |
| -------------------------------------------------------------------------------------- | ------------------------------------------- |
| `YGNodeClone`                                                                          | a node of the source                        |
| `YGNodeCalculateLayout`, `YGNodeCalculateLayout3D`                                     | a tree that holds nodes of the source       |
| `YGNodeSwapChild`, `YGNodeSetChildren`, `YGNodeRemoveChild`, `YGNodeRemoveAllChildren` | a node of its own                           |
| `YGNodeInsertChild`                                                                    | a node of its own, a child without an owner |
| `YGNodeFree`, `YGNodeReset`                                                            | a node of its own                           |
| `YGNodeFreeRecursive`                                                                  | a tree that took no node of the source      |
| The layout and style getters                                                           | the source                                  |

A layout copies a shared node before it writes it. `YGNodeSetChildren`,
`YGNodeRemoveChild` and `YGNodeRemoveAllChildren` let go of a child that another
node owns and leave it as it is.

The measure, min-content, baseline, clone and dirtied functions and the logger
run on whichever thread lays out, so they must allow that.

## Taking a child

`YGNodeSwapChild`, `YGNodeSetChildren` and `YGNodeInsertChild` can put a node of
the source into a thread's own tree. They write only its owner, its marks and
its depth record, with atomic operations, so they may run while other threads clone and lay out. The
node then belongs to the tree that took it. Two threads may take one node, but
which tree ends as its owner, if any, is not defined.

`YGNodeSetChildren` marks the owner that a child stores, for each child it takes,
until the call returns; a list of unowned nodes set on a node without children
needs no mark. `YGNodeGetOwner`, `YGNodeGetParent` and a copy of the node read the
owner without the mark, so a thread that holds the child too may call them
meanwhile.

A tree that another tree took a node from may only be cloned or freed. The node
is now written in place by its new owner, so the tree can no longer be laid out,
changed or read reliably.

## What may not run at once

- Any write to the source. A layout writes the nodes it visits and their
  children, as upstream does.
- A layout, a setter, `YGNodeRemoveChild` or `YGNodeSetChildren` that reaches a
  node you took, while another thread still uses that node: its owner writes it
  in place. Clone it and use the copy.
- `YGNodeLayoutGetDepth` and `YGNodeLayoutGetZ` on a node while another thread
  takes it: a node without a depth style reads them from its owner, which is then
  the other thread's tree. Taken, it [reads 0](depth.md) until laid out again.
- `YGNodeFreeRecursive` on a tree that took a node of the source: it frees that
  node.
- Two threads on one tree of their own, or `YGNodeInsertChild` of one child by
  two threads.
- A setter of a configuration that a tree in use has, and `Event::subscribe` or
  `Event::reset` during a layout.

Trees with no node in common may be configured and laid out on different
threads, each with its own configurations: the count of
[configuration changes](measurement-cache.md#changed-configurations) and the
mark of a read configuration are atomic. Trees may share a configuration that
no thread changes while one of them is laid out.

## What React Native does

React Native 0.89.1 lays a new revision out on the committing thread, outside the
lock of the revisions
([`ShadowTree.cpp`](https://github.com/react/react-native/blob/83347d9dad0e9049beaa0ed77826832534af0bc2/packages/react-native/ReactCommon/react/renderer/mounting/ShadowTree.cpp#L416-L419)),
so two commits can clone and lay out one revision at once. It copies a node's
`yoga::Node` and marks the children that seem to be the copy's own as detached
([`YogaLayoutableShadowNode.cpp`](https://github.com/react/react-native/blob/83347d9dad0e9049beaa0ed77826832534af0bc2/packages/react-native/ReactCommon/react/renderer/components/view/YogaLayoutableShadowNode.cpp#L335-L348)).
It takes only a child without an owner and clones any other
([`adoptYogaChild`](https://github.com/react/react-native/blob/83347d9dad0e9049beaa0ed77826832534af0bc2/packages/react-native/ReactCommon/react/renderer/components/view/YogaLayoutableShadowNode.cpp#L195-L221)),
so the takes it makes are of nodes that no tree owns.

## Tests

`tests/YGSharedTreeThreadsTest.cpp` runs each call of the table while a third
thread copies every node of the source, and `tests/YGConfigThreadsTest.cpp`
changes and reads configurations on several threads. CI runs both under
[ThreadSanitizer](ci.md).
