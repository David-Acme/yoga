# Depth

A third layout axis, along z, towards the viewer. A tree that does not use it
keeps the same node size and the same 2D layout code.

## Status

Experimental. The API is in [`YGNodeDepth.h`](../../../yoga/YGNodeDepth.h), for
C and C++ only: there is no Java, Kotlin or JavaScript binding.

What can still change:

- Any name, type or enum value in `YGNodeDepth.h`.
- Nodes that grow, shrink and are spaced along z, part 4 of the
  [plan](../plans/2026-12-21-depth-axis.md). Until then a node sized by its
  content can be deeper than what is around it.
- What a 3D layout costs, and when it recomputes.

Why the rules are these: the decision records for
[depth after the 2D layout](../decisions/0015-depth-after-the-2d-layout.md) and
for [depth limits](../decisions/draft-depth-limits.md). Worked examples:
[lay out depth](../guides/lay-out-depth.md).

## Calls

| Call                      | What it does                                         |
| ------------------------- | ---------------------------------------------------- |
| `YGNodeCalculateLayout3D` | The 2D layout, then the depth and z of every node    |
| `YGNodeCalculateLayout`   | The 2D layout only: depth and z stay as they were    |
| `YGNodeLayoutGetDepth`    | The size of the node along z                         |
| `YGNodeLayoutGetZ`        | From the back face of the parent to that of the node |
| `YGNodeSetMeasureFunc3D`  | Measures a leaf in width, height and depth           |

`availableDepth` is the depth of the box around the root. `YGUndefined`, or a
value that is not finite, means there is none. A negative value counts as 0.

A change of a depth style leaves the 2D tree clean, so `YGNodeIsDirty` does not
report it. Call `YGNodeCalculateLayout3D` after it. Results are not rounded to
pixels.

## Styles

| Property            | Setter `YGNodeStyleSet...` | Values                                | Default |
| ------------------- | -------------------------- | ------------------------------------- | ------- |
| Depth               | `Depth`                    | points, percent, auto                 | auto    |
| Minimum and maximum | `MinDepth`, `MaxDepth`     | points, percent                       | not set |
| Padding             | `DepthPadding`             | points, percent; back and front       | 0       |
| Inset               | `DepthPosition`            | points, percent, auto; back and front | auto    |
| Alignment of items  | `DepthAlignItems`          | back, center, front, stretch          | back    |
| Alignment of self   | `DepthAlignSelf`           | auto, back, center, front, stretch    | auto    |

A negative depth, minimum or maximum is not set. A negative padding is 0.
`YGDepthAlignAuto` is the parent's alignment of items for self, and back for
items. `YGNodeCopyStyle` copies the depth style. There is no depth margin,
border or gap.

The 2D properties `positionType` and `display` apply to depth too.

## Percentages

A percentage resolves against the containing depth:

| Node                     | Containing depth                                   |
| ------------------------ | -------------------------------------------------- |
| In the flow              | The parent's depth less its padding, when definite |
| `YGPositionTypeAbsolute` | The depth of its containing block, always          |
| The root                 | `availableDepth`                                   |

This is what places the nodes, after the 2D layout. What a leaf is
[offered](#depth-limits-and-3d-leaves) before it uses the stricter known depth.

A depth is definite when it does not come from the content: the depth style
resolves, the node is stretched, it is absolute with both insets, or it is a root
with an `availableDepth`. Where the containing depth is not definite, a
percentage depth is auto, a percentage minimum or maximum is not set, a
percentage padding is 0 and a percentage inset is ignored. Unlike vertical
padding in 2D, depth padding never looks at a width.

## The depth of a node

The first rule that applies gives it:

1. The depth style, when it resolves.
2. The root: `availableDepth`, when there is one.
3. Absolute with both insets: the containing depth less the insets.
4. In the flow, with auto depth and aligned stretch: the parent's depth less its
   padding. A percentage depth that does not resolve is not auto, so it does not
   stretch.
5. The content, plus the node's own padding. The content is what a
   [3D leaf](#depth-limits-and-3d-leaves) measures, else the deepest child in the
   flow.

Then the maximum applies, then the minimum, which wins over the maximum, as in
CSS. A node is never less deep than its padding.

What a child adds to its parent's content is worked out with no percentage to
resolve: its depth in points, or else its content plus its padding in points,
within its minimum and maximum in points. Absolute children and children under
`display: none` add nothing. Insets move a node and add nothing.

## Position

z is 0 at the back face of the parent and grows towards the viewer.

- A node in the flow starts at the parent's back padding. `center` adds half of
  the free depth, `front` all of it; the free depth is the parent's depth less
  its padding and the node's depth, and can be negative. `relative` then adds the
  back inset, or takes away the front one. `static` ignores insets.
- An absolute node with an inset is placed from the faces of its containing
  block: the back inset, or else the front one. Padding does not move it.
- An absolute node without insets is aligned in its parent, as a node in the
  flow, and is not stretched.
- The root is at 0, or at its inset when it is not `static`.

The containing block is the one of the 2D layout.

## Depth limits and 3D leaves

A 3D leaf is a node with a 3D measure function:

```c
YGSize3D measure(
    YGNodeConstRef node,
    float width, YGMeasureMode widthMode,
    float height, YGMeasureMode heightMode,
    float depth, YGMeasureMode depthMode);
```

All sizes are those of the content box. The 2D layout calls it for the width and
height, with the depth the leaf is offered, so a model can shrink to fit a
shallow window and the boxes around it adapt. After the 2D layout, a 3D layout
calls it once more for the depth, with the width and height exactly those of the
content box as laid out: `YGNodeLayoutGetWidth` less the padding and border.

### What a leaf is offered

A depth is **known** when the styles and `availableDepth` give it before the 2D
layout: a depth style that resolves, the root with an `availableDepth`, an auto
depth aligned stretch in the flow of a parent of known depth, or an absolute node
with both insets in a containing block of known depth. The **limit** of a node is
its depth when that is known, else the most it may take, else none:

| Node                     | The most it may take                                           |
| ------------------------ | -------------------------------------------------------------- |
| The root                 | Its maximum                                                    |
| In the flow              | The parent's limit less the parent's padding, else its maximum |
| `YGPositionTypeAbsolute` | Its containing block's limit less its insets, else its maximum |

A parent's limit passes down in every flex direction and in a grid. It is
bounded by the node's own maximum and minimum; the minimum wins, and no limit is
less than the padding. A minimum alone sets no limit where there is none.
Percentages resolve only against a known depth here. A node under
`display: none` is offered nothing and not measured. A `display: contents` box
has no limit of its own: its children take that of the box that holds them.
A 3D leaf that is itself a `display: contents` child has no box and is offered
nothing, also when the automatic minimum size measures it.

A 3D leaf is offered its limit less its depth padding:

| `depthMode`              | When                      | `depth`       |
| ------------------------ | ------------------------- | ------------- |
| `YGMeasureModeExactly`   | The leaf's depth is known | That depth    |
| `YGMeasureModeAtMost`    | It has a limit            | The limit     |
| `YGMeasureModeUndefined` | Nothing bounds it         | `YGUndefined` |

A leaf can be offered more than the depth it ends up with, where only the content
settles a percentage maximum or a stretch. Its 2D box is then the one for the
larger depth.

### The depth of a 3D leaf

The depth style, the insets or stretch give it, as for any node. Else its content
is what the function returns. The function is not asked for a depth that is
known. A negative or NaN depth is 0, with a warning. Then the padding, maximum
and minimum apply; a depth above the offer is not cut back by anything else.

The depth is kept until the content box, the limit, the direction or the config
changes, or the node is marked dirty, so a layout of an unchanged tree calls no
measure function. As in 2D, a function may depend only on its arguments and on
what the host reports with `YGNodeMarkDirty`. A leaf is measured for its box as
laid out, so its depth differs from that of a new tree only where that box does.

### The measure function

- A node has one measure function: the last call of `YGNodeSetMeasureFunc` or
  `YGNodeSetMeasureFunc3D` sets it, and `NULL` from either removes it.
- With either, `YGNodeHasMeasureFunc` is true, the node type is text and the node
  takes no children. `YGNodeClone` copies it; `YGNodeCopyStyle` does not.
- A 3D function that replaces a 3D one keeps the depth limit for the next 2D
  layout, and drops the measured depth. From a 2D function or from none, a node
  has no limit until a 3D layout.
- `YGNodeSetMeasureFunc3D` marks the node dirty when it changes the function.
  `YGNodeSetMeasureFunc` does not: after it replaces a function, call
  `YGNodeMarkDirty`, as between two 2D functions.

### When a leaf is measured again

A 3D layout marks dirty each leaf whose limit changed, in value or mode, and the
nodes above it, and nothing else. No dirtied callback runs for the tree being laid
out. `YGNodeCalculateLayout` offers each leaf the depth its last 3D layout offered
it, and none before the first.

## `display`

- `none`: the node and everything below it have depth 0 and z 0.
- `contents`: the node has depth 0 and z 0, its depth style is ignored, and its
  children are laid out in its parent.
- The root is laid out whatever its display, as in 2D.

## When results change

Getters read what the last 3D layout left. A change of style changes none until
the next one. They read 0:

- before a 3D layout;
- for a node taken out of its parent by `YGNodeRemoveChild`,
  `YGNodeRemoveAllChildren`, `YGNodeSwapChild` or `YGNodeSetChildren`, as its 2D
  results are reset then. `YGNodeRemoveChild`, `YGNodeRemoveAllChildren` and
  `YGNodeSwapChild` leave a child that another node owns as it is.

A node with no depth style, and none below it, keeps no depth or z of its own:
they are read from its parent. Such a node reads 0 from the moment its parent
changes until it is laid out again, also where 2D results are kept: the new child
of `YGNodeSwapChild`, a child that `YGNodeSetChildren` or `YGNodeInsertChild`
brings from another parent or from `YGNodeClone`, and a clone itself. A node with
a depth style, or one below it, keeps its results in those cases.

A 3D layout of a cloned tree takes its own copies of shared children, as a 2D
layout does, so the original keeps its results.

## Cost

Instructions for one layout of a clean tree of 2,101 nodes (100 rows of 20
leaves), x86-64, Release:

| Layout                             | GCC       | Clang     |
| ---------------------------------- | --------- | --------- |
| `YGNodeCalculateLayout`            | 666       | 879       |
| 3D, no depth style, no depth given | 703       | 924       |
| 3D, one leaf with a depth          | 10,467    | 13,090    |
| 3D, every leaf with a depth        | 859,760   | 969,652   |
| 3D, one 3D leaf                    | 15,920    | 19,548    |
| 3D, every leaf a 3D leaf           | 1,470,554 | 1,666,643 |

The pass that offers the limits runs only once a 3D measure function has been set
somewhere in the process. From then on every 3D layout of a tree with depth pays
it, with 3D leaves or without: with a depth on every leaf and no 3D leaf, GCC
takes 1,288,126 instructions and Clang 1,469,843.

- A node with a depth style, and each of its ancestors, holds a
  [block](node-storage.md) of 40 bytes and a depth record of 128. Style and tree
  calls allocate them.
- A 3D layout visits the nodes with a record and their children. It caches no
  depth result but that of a 3D leaf, so it does that each time.
- The depth passes allocate nothing, except the record of a root that has none,
  the first time it is given an `availableDepth`, and the copies of shared
  children.
