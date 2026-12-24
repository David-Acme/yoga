# 0043. Depth limits come down before the 2D layout

Status: Accepted, 2026-12-22 (auditor).

## Context

[Decision 0015](0015-depth-after-the-2d-layout.md) lays out depth after the 2D
layout, from styles and `availableDepth` alone. A 3D model cannot shrink to fit
a shallow window that way, because a leaf never learns how much depth it is
offered. Part 3 of the [plan](../plans/2026-12-21-depth-axis.md) adds a 3D
measure function. Its width and height can depend on the depth offered, so the
limit has to reach the leaf before the 2D layout. The
[study](../spikes/2026-12-21-depth-axis.md) (section 3.3) proposed the order.

## Terms

- A depth is **known** when it can be found before the 2D layout, from styles and
  `availableDepth` alone. CSS calls that
  [definite](https://www.w3.org/TR/css-sizing-3/#definite): found without
  performing layout. A depth that stretch takes from a parent sized by its
  content is definite for placing nodes, but it is not known.
- The **limit** of a node is the depth of its border box that is offered to it:
  its own depth when that is known, else the most it may take, else none.
- A **3D leaf** is a node with a 3D measure function. It is offered the limit of
  its content box: the limit less its depth padding, with a mode.

## The rules

| #   | Rule                                                                                                                                                                                                                                                                                                       | The case that decides it                                                                                                                      | Source                                                                                                                                                                                                                                                                 |
| --- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 1   | A limit comes from `availableDepth`, from a depth that is known, or from a maximum. Without any of them there is none, and the mode is undefined.                                                                                                                                                          | No `availableDepth`, no depth style: the leaf is offered undefined depth.                                                                     | [Available space](https://www.w3.org/TR/css-sizing-3/#available)                                                                                                                                                                                                       |
| 2   | Every child in the flow is offered its parent's limit less the parent's padding, whatever the flex direction and in a grid.                                                                                                                                                                                | A row 100 deep with 10 of padding on each face: both of its leaves are offered at most 80.                                                    | Depth is no main axis of a row, column or grid. visionOS stacks pass the proposal on ([WWDC25 273](https://developer.apple.com/videos/play/wwdc2025/273/))                                                                                                             |
| 3   | A node sized by its content passes its limit on, bounded by its own maximum and minimum.                                                                                                                                                                                                                   | A root 100 deep, a child with auto depth and a maximum of 60: its leaf is offered at most 60.                                                 | [Fit-content size](https://www.w3.org/TR/css-sizing-3/#fit-content-size); 2D bounds the size content is measured at in the same way (`constrainMaxSizeForMode`)                                                                                                        |
| 4   | The minimum wins over the maximum, and no limit is less than the padding. A minimum alone sets no limit where there is none.                                                                                                                                                                               | Minimum 70, maximum 30: 70. A leaf with a minimum of 50 and nothing around it is offered undefined depth, and is at least 50 deep.            | [CSS 2 §10.7](https://www.w3.org/TR/CSS2/visudet.html#min-max-heights), [decision 0028](0028-minimum-wins-over-maximum.md)                                                                                                                                             |
| 5   | A limit of 0 is a limit, not the lack of one. A negative `availableDepth` is 0, one that is not finite is none, and a negative minimum or maximum is not set.                                                                                                                                              | `availableDepth` 0: the leaf is offered exactly or at most 0, not undefined.                                                                  | The rules of the [depth reference](../reference/depth.md)                                                                                                                                                                                                              |
| 6   | The mode is exactly when the leaf's own depth is known, at most when it has a limit, else undefined.                                                                                                                                                                                                       | A leaf with a depth of 40: exactly 40. The same leaf with auto depth in a root 100 deep: at most 100.                                         | The measure modes of the 2D layout                                                                                                                                                                                                                                     |
| 7   | A percentage resolves against a depth that is known, and no other. Against any other, depth is auto, a minimum or maximum sets no limit, padding is 0 and an inset is ignored.                                                                                                                             | A leaf with a maximum of 50% under a parent sized by its content: no bound from the maximum.                                                  | [CSS 2 §10.5](https://www.w3.org/TR/CSS2/visudet.html#the-height-property), [§10.7](https://www.w3.org/TR/CSS2/visudet.html#min-max-heights)                                                                                                                           |
| 8   | An auto depth aligned stretch in the flow of a parent of known depth is known. Under a parent sized by its content it is not, and the node passes on the limit it got. A percentage depth never stretches.                                                                                                 | A stretched leaf in a root 100 deep: exactly 100. The same leaf in a root with no `availableDepth`: at most the root's maximum, or undefined. | [css-flexbox-1 §9.8](https://www.w3.org/TR/css-flexbox-1/#definite-sizes); rule 4 of the [reference](../reference/depth.md#the-depth-of-a-node)                                                                                                                        |
| 9   | An absolute node is offered the limit of its containing block, padding included, less the insets it has. It is known when both insets are set and the containing block's depth is known.                                                                                                                   | A containing block 100 deep, insets 10 and 20: exactly 70. One inset of 10, or none: at most 90, or 100.                                      | [css-position-3](https://www.w3.org/TR/css-position-3/#abspos-auto-size): stretch-fit with both insets, else fit-content of what the insets leave. 2D measures an absolute child without a width at its containing block's width (`yoga/algorithm/AbsoluteLayout.cpp`) |
| 10  | A node under `display: none` is offered nothing and measured by nothing. A `display: contents` box has no limit of its own: its children take the one of the box that holds them. A 3D leaf that is a `display: contents` child is offered nothing, also by the automatic minimum size, which measures it. | A leaf under a `contents` box in a root 100 deep is offered at most 100, whatever the depth style of the box.                                 | [css-display-3](https://www.w3.org/TR/css-display-3/#box-generation)                                                                                                                                                                                                   |
| 11  | A 3D layout of a clone takes its own copies of the shared nodes before it writes a limit. `YGNodeClone` copies the function, the limit and the measured depth.                                                                                                                                             | A clone laid out with another `availableDepth`: the original's leaf keeps its limit and results, and is not dirty.                            | [Depth reference](../reference/depth.md#when-results-change)                                                                                                                                                                                                           |
| 12  | A leaf whose limit changed, in value or mode, is marked dirty, and so are the nodes above it. Nothing else is. No dirtied callback runs for the tree being laid out.                                                                                                                                       | `availableDepth` changes from 100 to 50: the leaf is measured again, its flat siblings are not.                                               | [Study](../spikes/2026-12-21-depth-axis.md) 6.3                                                                                                                                                                                                                        |
| 13  | `YGNodeCalculateLayout` offers each 3D leaf the depth its last 3D layout offered it, and none before the first. A new 3D function inherits it; a 2D function or `NULL` drops it.                                                                                                                           | A 2D layout after a 3D one gives the same boxes.                                                                                              | It reads no depth style: [decision 0015](0015-depth-after-the-2d-layout.md)                                                                                                                                                                                            |

## The depth of a 3D leaf

A 3D leaf takes its depth as any node does: from its depth style, its insets or
stretch. Else its content is what the function returns when it is asked after the
2D layout, with the width and height exactly those of the content box as laid
out, and the limit above. Then padding, maximum and minimum apply. A negative or
NaN depth is 0.

## The two measure functions

A node has one measure function. The last call of `YGNodeSetMeasureFunc` or
`YGNodeSetMeasureFunc3D` sets it, and `NULL` from either removes it.
`YGNodeHasMeasureFunc` is true for both, the node type becomes text for both, and
neither takes children. A clone copies the function, and `YGNodeCopyStyle` does
not. The Java, Kotlin and JavaScript bindings have no 3D function: to them such a
node is a node with a measure function.

## Options considered

### How a limit reaches the leaf

- **A pass before the 2D layout, which is unchanged (chosen).**
- **A third axis in the 2D core and its cache.** Lost: every node would pay. See
  the study, 3.2.
- **Repeat the 2D layout until depth settles.** Lost: it may not settle. It
  would be the only way to give rules 7 and 8 the depth that the content gives.
  Reopen if a host needs that, with a fixed number of passes and its cost
  measured.

### A limit for a depth that only the content gives (rules 7 to 9)

- **Offer what bounds the content, not the depth it turns out to be (chosen).**
  The leaf may be offered more than the depth it ends up with, where a
  percentage maximum or stretch applies only afterwards. Its box in 2D is then
  the one for the larger depth.
- **Offer nothing there.** Lost: a model would ignore the window's depth inside
  any content-sized box.

### One measure function or two

- **One, the last setter wins (chosen).** The 2D results do not depend on which
  call lays the tree out.
- **Two, the 3D one used by 3D layouts.** Lost: the two layouts would measure
  different content, and switching between them would have to dirty nodes on
  every layout. Reopen if a host wants a cheap 2D function beside the 3D one.
- **`NULL` removes only the function of its own kind.** Lost: two rules instead
  of one, and `YGNodeSetMeasureFunc(node, NULL)` has to remove either anyway,
  since `YGNodeHasMeasureFunc` is true for both.

### How the 2D layout calls the 3D function

- **A 2D function of the engine's own, installed beside it (chosen).** It reads
  the limit and drops the depth. The 2D layout has no new instruction.
- **A branch in `Node::measure`.** Lost: every measured leaf would pay.

### Where the depth of a leaf comes from

- **Ask after the 2D layout, at the final size (chosen).**
- **Keep the depth of one of the 2D layout's calls.** Lost: which calls run, and
  with which sizes, depends on the caches, so the depth would depend on history.
  Two fixed sizes make no call at all.

### Which final size

- **The content box as laid out, `YGNodeLayoutGetWidth` less padding and border
  (chosen).** It is what the host draws, and a depth then differs from that of a
  new tree only where a box the host can read differs.
- **The unrounded size that the 2D layout keeps, as 2D measure calls get.** Lost:
  it can differ from a new tree's by the last places of a float where every
  public value agrees, and the depth then shows that hidden history. With
  10,000 seeds of 30 steps the oracle found 3 such steps in the flex pass and 3
  in the grid pass, and none at the size as laid out; grid seed 24 gave depths of
  12.8324995 and 12.8325005 with equal boxes. The boxes are the same either way,
  as the depth is measured after the 2D layout. Reopen if a host needs the depth
  of the unrounded box.

### Keeping that depth

- **Keep it until the size, the limit, the direction or the config version
  changes, or the node is marked dirty (chosen).** A 3D layout of an unchanged
  tree calls no measure function, as a 2D one does.
- **Ask on every 3D layout.** Lost: simpler, and nothing could be stale, but a
  host would pay for every model on every frame. Reopen if the kept depth is
  ever found stale.

### Dirtied callbacks

- **Not called for the tree being laid out (chosen).** The layout in progress
  cleans those nodes; a host would otherwise schedule another layout, or start
  one from inside this one. Nodes above the root being laid out are marked as
  `YGNodeMarkDirty` would.
- **Called.** Lost for the reason above. Reopen if a host needs to hear that a
  limit changed.

## Decision

The rules above. `YGNodeCalculateLayout3D` takes limits down the nodes with a
depth record, runs the 2D layout, and then finds depths and z positions as
before.

## Consequences

- A tree without depth keeps its node size and runs no new instruction in 2D.
- A depth record grows from 88 to 128 bytes, for the function, the limit and the
  kept depth.
- A 3D layout walks the records once more, to hand the limits down, once any 3D
  measure function has been set in the process. Before that a process-wide flag
  skips the walk. The flag is never cleared.
- A percentage bound or a stretch that only the content settles does not reach
  the measure function (rules 7 and 8).
- A measure function has to be a function of its arguments and of what the host
  reports with `YGNodeMarkDirty`, as in 2D.

## Confirmation

`tests/YGNodeDepthMeasureTest.cpp` has a case for each rule.
`tests/YGNodeDepthSolverTest.cpp` checks the limits and depths of random trees
against a second solver, and the oracle with `--depth` compares a live tree with
a fresh one. [What depth limits do to history](../spikes/2026-12-22-depth-limits-history.md)
records the figures.
