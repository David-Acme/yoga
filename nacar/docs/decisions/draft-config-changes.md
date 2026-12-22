# Draft. A changed configuration shows wherever its nodes are

Status: Proposed, 2026-12-22.

## Context

A node answers from its layout cache when its own configuration has not
changed. A setter such as `YGConfigSetErrata` knows no node, so a clean node
above, with another configuration, answered from its cache and never reached
the changed one. The layout then differed from that of a new tree, and stayed
so until something else dirtied that path.
[0029](0029-item-limits-in-the-cache-key.md) names the case as a limit. A
point scale set to 0 that way also left the values rounded at the old scale,
which rounding does not rewrite at scale 0.

React Native keeps a configuration in every node and calls its setters when it
creates or clones one, before `YGNodeSetConfig`. So a change must not cost a
tree that cannot be affected by it, and the list of nodes of a configuration is
not available without a registry.

## Options considered

1. One count of configuration changes, kept by the root of the last layout. A
   root with an old count walks the whole tree and dirties the path to each
   node whose configuration changed. Lost: dirtying writes nodes, also ones
   that another tree holds, which a clone may not; it calls the dirtied
   functions; and a subtree moved into a tree that was laid out after the
   change keeps what it computed, unless each insertion walks it. It would be
   reopened if the check below the cache had to go.
2. A configuration keeps the list of its nodes and dirties them. Lost: it
   costs memory and time at every node, and the setter would write trees on
   other threads.
3. A count per tree. Lost: a setter does not know which trees hold its nodes,
   and a configuration can serve several.
4. A count of 64 bits, to rule out wrapping. Lost: `LayoutResults` and `Config`
   would grow. It would be reopened if a count of 32 bits could wrap in use.
5. One count of the changes a cached layout can depend on, a stamp of it in
   each cached layout, and a check below a node only where its cache would
   answer. Chosen.

## Decision

- A configuration is marked when a layout reads it. A setter that changes what
  layout reads counts only on a marked configuration, and takes the mark away.
  `Config::getVersion` still counts every change of that configuration.
- The count of the last counted change of each configuration is kept in it, and
  the count at which a cached layout was computed or checked in
  `LayoutResults::configVersion`. React Native writes that field, so it keeps
  its name.
- Where the node's count is not the current one, `isCacheStale` compares each
  configuration at or below the node with the stamp of its node. A node that the
  walking tree owns keeps the answer. A node shared with another tree is only
  read. A `display: contents` node has no layout and its configuration is not
  read; a hidden subtree keeps no cache and is skipped.
- `YGNodeSetConfig` with an equal configuration drops the cache if the old one
  changed after it was computed, and else marks the new one.
- Pixel rounding is told of a new point scale factor under the same condition
  as the count.

The count is loaded once for each node visit, before the check and the
computation, and that value is stored. It is atomic and relaxed: a
configuration is not changed while a tree that uses it is laid out, so whatever
hands the tree to a thread hands it the change, and a count read late for
another tree's configuration only leaves an older stamp.

## Consequences

- With no counted change since a layout, a visit costs one load and one
  compare where it loaded the configuration's version before. `Node`,
  `LayoutResults` and `Config` keep their sizes.
- With the change, GCC stopped inlining `yoga::dimension`, which put two
  resizes of a nested tree of 10000 nodes above the instruction gate, at
  +0.102% and +0.107%. It is now always inlined.
- After a counted change, the next layout of every tree checks its nodes once,
  also a tree that cannot be affected. In a list of 6001 nodes with a
  configuration each, that is about 350,000 instructions.
- A setter on a configuration that no layout has read counts nothing, so
  adding or replacing nodes that carry their own configuration costs other
  nodes nothing.
- The count has 32 bits and skips 0. A change reads as older than a stamp after
  2^31 counted changes, and a node would then keep a layout that its
  configuration had changed under. Each counted change needs a layout that read
  the configuration since its last one, so this takes 2^31 layouts of changed
  configurations between two layouts of one tree. The generation count of
  `calculateLayout` wraps after 2^32 layouts.
- `YGConfigSetUseWebDefaults` counts too, for what layout reads of it (the
  default flex shrink and the flex shorthand). The flex direction and align
  content that a new node takes from it are set at construction and stay.
- With `FlexBasisKeptBetweenPasses`, a stored flex basis outlives a change as
  it outlives others, and with `PixelGridRoundingFeedsLayout` the earlier
  rounding keeps reading what it wrote.

## Confirmation

`tests/YGConfigChangeTest.cpp` compares a live tree with a new one for each
setting, in seven places, and for a clone, a moved subtree and a new
configuration. `tests/YGConfigThreadsTest.cpp` changes and reads configurations
on several threads under ThreadSanitizer.

## Sources

- React Native sets up the configuration of a clone and then gives it to the
  node:
  [`YogaLayoutableShadowNode.cpp`](https://github.com/react/react-native/blob/83347d9dad0e9049beaa0ed77826832534af0bc2/packages/react-native/ReactCommon/react/renderer/components/view/YogaLayoutableShadowNode.cpp#L128-L129)
- [The C++ memory model: data races](https://en.cppreference.com/w/cpp/language/memory_model.html#Threads_and_data_races)
