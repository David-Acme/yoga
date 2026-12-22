# Draft: round only the subtrees that changed

Status: Proposed

## Context

The rounding pass visited every node on every layout. With one leaf changed in a
tree of 2001 nodes, rounding was most of the instructions of the layout, and an
interface framework does that on every frame. After
[pixel rounding from unrounded edges](draft-pixel-rounding.md) a skip is
possible: a pass reads only values that layout wrote, so a subtree that was not
laid out and starts at the same part of a pixel gets the values it has.

## Decision

The pass computes each node in physical pixels counted from the whole pixel its
parent's leading edge is in. Each node keeps the part of a pixel its own leading
edge was at, as two floats, and a 32-bit stamp. A subtree is skipped when the
stamp is the current one and the part of a pixel is the same. The rules are in
[the reference page](../reference/rounding.md#when-it-runs).

The stamp is cleared by what writes a layout: a performed layout of the node, an
absolute child placed below static boxes, a grid item laid out while its grid is
only measured, and a layout started on a node with an owner. A count shared by
the process makes every tree visit again after a change that alters rounding
with no layout.

A pass that can change a node without a layout of it must tell the embedder. It
compares the public values it is about to write with those there, wherever the
node or a node above it does not already have `hasNewLayout`, and sets the flag
on what differs and on the way to it
([reference](../reference/layout-algorithm.md#the-new-layout-flag)).

A layout of a node with an owner that is answered from the cache at the size the
node has leaves its public size as it was. Before, it wrote the unrounded size
there, and only a root was rounded again, so the second of two equal calls gave
another result than the first. A measured leaf answered from a cached
measurement of another size is laid out and rounded as after a miss, since the
restored size would not be that of its unrounded one. After a layout of an owned
node that writes, its owners drop their cached layouts: before, the next layout
of the root kept what the inner one had written
([reference](../reference/layout-algorithm.md#a-layout-started-below-the-root)).
These results depended on the history, so the fixes have no erratum.

A full pass over the tree stays as the check: `isRoundedAsByFullPass` runs the
same code without writing and without skipping.

## Consequences

- After one leaf changes, the pass visits the leaf's path and the siblings along
  it. A row that grows by whole pixels moves the rows below without visiting
  them. The figures are in the
  [study](../spikes/2026-12-22-round-only-what-changed.md).
- The public results are those of a full pass. The has-new-layout flags cover
  what that pass changes, which a pass from unrounded edges did not do before.
- Always visited: a `Text` node with children, and every node above a descendant
  that has another point scale factor.
- A `Node` stays 680 bytes: the unrounded size is the raw size, which frees the
  room for the key and the stamp.
- A config change makes the next layout of every tree a full pass, not only of
  the trees that use that config.
- `Node::setNodeType` is inline and moves the count, so the count is exported
  from a shared library. A Windows DLL does not share it with a program that
  calls the method through the C++ headers; `YGNodeSetNodeType` is not
  affected.
- New code that writes a layout outside a performed layout of the node must
  clear the stamps above it. The history oracle fails when it does not.
- An embedder that clears the flags pays the comparison, which the bench does not
  see: in a list of 2000 nodes, 0.7 % more instructions when a row grows by whole
  pixels, 2.7 % by part of a pixel and 0.5 % when the root is resized (GCC,
  against the same code without the comparison).
- Cloning a whole tree and laying it out takes 3.4 % to 4.8 % more instructions
  than on `45542072`, about 27 per node: the shared marks and the 16 bytes a
  `Node` grew with [rounding from unrounded edges](draft-pixel-rounding.md).

## Options considered

1. Keep the absolute origin of the last rounding, two doubles. Exact and simple.
   Lost: a subtree that moves is visited again, so a list whose row grows takes
   37 % to 46 % more instructions than the chosen design, and a `Node` is 8
   bytes larger. Reopen if a public value comes to depend on the absolute
   position.
2. Carry "an ancestor moved" down the pass and compare each node's position with
   the one it had. Same size. Lost for the same reason: it cannot tell a move by
   whole pixels from any other. A shared node makes it harder, since an original
   laid out again must not fool its clones.
3. Use `hasNewLayout` as the sign of a change. Lost: it is the embedder's flag,
   and it may clear it, or not, at any time.
4. Round each node when a getter first reads it. Lost: getters are `const` and
   may be called from several threads, and every getter would pay.
5. Use the generation count of the layout. Lost: a node that was not visited
   keeps an old count whether or not an ancestor moved, and the count does not
   see a change of scale, config or parent.
6. Compare the unrounded values with those of the last pass. Lost: finding what
   changed would visit every node, which is what has to be avoided.
7. For the flags, set `hasNewLayout` on every node the pass visits. Lost: it
   would flag nodes whose values did not change, and the embedder would read
   them again.
8. Compare every visited node, flagged or not. Lost: a node that already has the
   flag, and is read anyway, would pay for nothing.

## Confirmation

`tests/YGRoundingSkipTest.cpp` counts the nodes a pass computes and checks each
case against a full pass, and runs random histories with and without skipping.
`tests/YGOwnedNodeLayoutTest.cpp` checks layouts started below the root against
new trees. `tests/YGRoundingFlagTest.cpp` reads trees only where
the flags lead, among them random ones. The history oracle does that check after
every layout, for flex, grid and the extended pass with clones, also at point
scale factors 1, 1.5, 2, 3 and 100 (`HistoryOracle.SkippedRoundingMatchesFullPass`). The bench
scenarios `list … grow-whole`, `list … grow-fraction` and `… clone-leaf` hold the
instruction counts.

## Sources

- [CSS Values 4, rounding](https://www.w3.org/TR/css-values-4/#round-func).
- Upstream's pass, which visits every node:
  [`PixelGrid.cpp`](https://github.com/react/yoga/blob/main/yoga/algorithm/PixelGrid.cpp).
