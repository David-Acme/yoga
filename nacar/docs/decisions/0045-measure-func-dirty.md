# 0045. A changed measure function dirties its node

Status: Accepted, 2026-12-23 (auditor).

## Context

`YGNodeSetMeasureFunc` and `YGNodeSetMinContentMeasureFunc` left a laid out node
clean. The next layout kept the sizes of the old function, so a live tree
differed from a new one: a leaf 40 high stayed 40 where a new tree gives 70, or
0 after `NULL`. After `NULL` the host could not even repair it, because
`YGNodeMarkDirty` asserts a measure function.
`YGNodeSetMeasureFunc3D` already marks the node when its function changes
([0043](0043-depth-limits.md)).

The hosts read for this decision set the function on a node as they build it, and
mostly the same one for every node:

| Host and commit                       | What it does                                                                                                                                                                                                                                                                                         |
| ------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| React Native `c6d47f8c`               | [One static function](https://github.com/react/react-native/blob/c6d47f8c7840c141348e33a16c0fb087b4eda76a/packages/react-native/ReactCommon/react/renderer/components/view/YogaLayoutableShadowNode.cpp), set in the constructor of a node. A clone copies it. `enableMeasurement` sets the same one |
| Litho `874232fc`                      | [Singletons](https://github.com/meta/litho/blob/874232fc26d601697583b485704cbdc5560e243d/litho-core/src/main/java/com/facebook/litho/Resolver.kt), and the node's own function, on nodes being built                                                                                                 |
| Ink `011b1d1e`                        | [Once, when it creates a text node](https://github.com/vadimdemedes/ink/blob/011b1d1eea07ef16cfd0c2c8e1e8ef45ef03f098/src/dom.ts)                                                                                                                                                                    |
| The Java and JavaScript bindings here | One native function for every function of the host                                                                                                                                                                                                                                                   |

Upstream Yoga [only stores the pointer](https://github.com/react/yoga/blob/314274dac769a0be8ceea2251c80009823fecbd9/yoga/node/Node.cpp)
and [asks the host to mark the node](https://www.yogalayout.dev/docs/advanced/external-layout-systems)
when content changes. Taffy [marks the node](https://github.com/DioxusLabs/taffy/blob/6552ae5054ca75803adb724dccb2df611c01de94/src/tree/taffy_tree.rs)
on every `set_node_context`, also with the same value.

## Decision

- Each of the two setters marks the node dirty when the pointer changes, to
  `NULL` too, and only then.
- The Java and JavaScript bindings give core the change they alone can see: when
  a host function replaces another, they take the native function away and set it
  again. The same host function set again does nothing.

It changes live results only, so it has no erratum
([decision 0003](0003-errata-policy.md)).

## Consequences

- Setting the same function costs a comparison. React Native, Litho and Ink set
  it on new nodes, which are dirty already, so they lay out nothing more.
- A binding host that makes a new function object for every update now measures
  that node again each time. Core cannot know that two functions measure alike.
  Such a host keeps one function and marks the node when its content changes.
- A host that called `YGNodeMarkDirty` after replacing a function can keep doing
  so.

## Options considered

- **Leave it to the host**, as upstream. Lost: after `NULL` there is no call that
  repairs the node, and a binding host cannot tell that core needs one. Reopen
  if a host replaces functions that measure alike and pays for it.
- **Mark on every call**, as Taffy. Lost: a host that sets the function again on
  each update would measure every leaf again.
- **`YGNodeMarkDirty` from the bindings** instead of taking the function away.
  Lost: it asserts a measure function, and a node can have a min-content one
  alone.

## Confirmation

`dirty_node_when_measure_func_changes` and
`dirty_node_when_min_content_measure_func_changes` in
`tests/YGDirtyMarkingTest.cpp`, the test of the same behaviour in
`javascript/tests/YGMeasureTest.test.ts`, and
`java/tests/com/facebook/yoga/YogaNodeTest.kt`.

## Sources

The links above, read on 2026-12-22.
