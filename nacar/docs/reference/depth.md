# Depth

A third layout axis, along z, towards the viewer. A tree that does not use it
keeps the same node size and the same 2D layout code.

## Status

Experimental. The API is in [`YGNodeDepth.h`](../../../yoga/YGNodeDepth.h), for
C and C++ only: there is no Java, Kotlin or JavaScript binding.

What can still change:

- Any name, type or enum value in `YGNodeDepth.h`.
- The depth of a node that takes it from its content. Depth limits, part 3 of the
  [plan](../plans/2026-12-21-depth-axis.md), will bound it by what is around it.
- What a 3D layout costs, and when it recomputes.

Why the rules are these:
[decision record](../decisions/0015-depth-after-the-2d-layout.md). A worked example:
[lay out depth](../guides/lay-out-depth.md).

## Calls

| Call                      | What it does                                         |
| ------------------------- | ---------------------------------------------------- |
| `YGNodeCalculateLayout3D` | The 2D layout, then the depth and z of every node    |
| `YGNodeCalculateLayout`   | The 2D layout only: depth and z stay as they were    |
| `YGNodeLayoutGetDepth`    | The size of the node along z                         |
| `YGNodeLayoutGetZ`        | From the back face of the parent to that of the node |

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
5. The content: the deepest child in the flow, plus the node's own padding.

Then the maximum applies, then the minimum, which wins over the maximum, as in
CSS. A node is never less deep than its padding.

What a child adds to its parent's content is worked out with no percentage to
resolve: its depth in points, or else its own content plus its padding in points,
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
leaves), x86-64:

| Layout                             | GCC     | Clang   |
| ---------------------------------- | ------- | ------- |
| `YGNodeCalculateLayout`            | 887     | 1,000   |
| 3D, no depth style, no depth given | 918     | 1,036   |
| 3D, one leaf with a depth          | 10,745  | 14,408  |
| 3D, every leaf with a depth        | 923,216 | 998,073 |

- A node with a depth style, and each of its ancestors, holds a
  [block](node-storage.md) of 40 bytes and a depth record of 88. Style and tree
  calls allocate them.
- A 3D layout visits the nodes with a record and their children. It caches no
  depth result, so it does that each time.
- The depth passes allocate nothing, except the record of a root that has none,
  the first time it is given an `availableDepth`, and the copies of shared
  children.
