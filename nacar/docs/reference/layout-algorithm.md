# Layout algorithm

How one call to `YGNodeCalculateLayout` computes a tree today. The code is in
`yoga/algorithm/`. Names are explained in the [glossary](../CONTEXT.md).

## The pass

`calculateLayout` in `CalculateLayout.cpp` does this for the root:

1. It takes a new generation count.
2. It chooses the root's width and height constraints. A definite style size
   gives `StretchFit`. Otherwise a maximum size gives `FitContent`. Otherwise
   the owner size is used, as `StretchFit`, or as `MaxContent` when it is
   undefined.
3. It may measure the root at its max-content width first. This happens only
   when the root has no width to fill, a child uses a percentage of that width,
   and the `ContentSizedPercentWidthUnresolved` [erratum](errata.md) is off. A
   default configuration has it on.
4. It calls `calculateLayoutInternal` for a full layout.
5. It positions the root and [rounds](rounding.md) the results.

## The new-layout flag

`hasNewLayout` tells the code that embeds Yoga where to look: it starts at the
node it laid out, reads each node that has the flag, clears it, and goes on to
the children. Following the flags that way gives the same public values as
reading the whole tree under that node.

- A full layout sets the flag on each node it lays out.
- Rounding sets it on each node whose public position or size it changes, and on
  every node between the root and that node, `display: contents` ones included.
  It sets none where neither the node nor anything below it changed. The pass of
  the erratum [`PixelGridRoundingFeedsLayout`](errata.md) sets none.
- A grid that lays out a baseline aligned item while the grid is only measured
  sets it on the nodes above the item.

## A layout started below the root

`YGNodeCalculateLayout` on a node that has an owner lays it out and rounds it
from the origin, as a root, with what the arguments give it. Its owners drop
their cached layouts, so the next layout of the root visits it again and gives
the tree what a new one has.

Answered from the node's cache at the size the node has, it changes no public
value, and the owners keep their layouts. A leaf with a measure function can be
answered from a cached measurement of another size. That is laid out as above.

## One node

`calculateLayoutInternal` is the entry for every node. It first asks the
[cache](measurement-cache.md). On a miss it calls `calculateLayoutImpl`, then
stores the result. A full layout also writes the node's layout size, sets
`hasNewLayout` and clears the dirty flag. A measurement does none of these,
though a computed one does write the direction, margin, border and padding.

`calculateLayoutImpl` does this:

1. It resolves the direction, margin, border and padding.
2. A node with a measure function is measured, and returns.
3. A node without children is sized from its style, and returns. A grid or
   [grid lanes](grid-lanes.md) container without children goes on, because its
   tracks give it a size.
4. A measurement of a node whose size is already fixed returns here.
5. It clones shared children before it changes them (copy-on-write).
6. It dispatches by `display`: grid lanes (only with the experimental feature),
   grid (`grid/GridLayout.cpp`), or flex. Code that asks which of these a box is
   uses `isGridContainer` or `isFlexContainer` (`GridContainer.h`), not
   `display`: without their feature grid lanes are a flex container.

## Start and end

In a flex container `start` and `end` are the edges of the container's writing
mode, and `flex-start` and `flex-end` the edges where its flex flow starts and
ends. They differ with `row-reverse` and `column-reverse` on the main axis, and
with `wrap-reverse` on the cross axis.

Flex layout places by the flex pair. `toFlexJustification` turns a
`justify-content` into it, and `toFlexCrossAlignment` an `align-content` or the
alignment of an item ([`Align.h`](../../../yoga/algorithm/Align.h)). Items are
placed in three places, which all call it: cross-axis alignment, line alignment
and the static position of an absolute child. `resolveChildAlignment` returns
the value of the style, so code that only asks about `stretch` or `baseline`
does not translate.

## Flex steps

The code marks each step with a `STEP` comment.

| Step | What it does                                            |
| ---- | ------------------------------------------------------- |
| 1    | Resolves the main and cross axes                        |
| 2    | Finds the available inner size                          |
| 3    | Finds each item's flex basis (`FlexBasis.h`)            |
| 4    | Collects items into flex lines (`FlexLine.cpp`)         |
| 5    | Resolves flexible lengths on the main axis              |
| 6    | Justifies the main axis and finds the line's cross size |
| 7    | Aligns items on the cross axis                          |
| 8    | Aligns the lines, for wrapping and baseline containers  |
| 9    | Sets the container's measured size                      |
| 10   | Sets trailing positions, for reversed directions        |
| 11   | Sizes and positions absolute descendants                |

Steps 4 to 7 run once for each line.

Related code:

- `Baseline.cpp`: baseline alignment.
- `AbsoluteLayout.cpp`: absolute children, laid out by their containing block.
- `MinContent.h`: min-content sizes, used by the automatic minimum size when the
  `MinSizeUndefinedInsteadOfAuto` erratum is off, by a fit-content row wider
  than its space when `FitContentRowKeepsMaxContentWidth` is off, and by the
  floor of a fit-content wrapping row under `WebFlexBasis`. A percentage padding
  or margin of a box inside the one being sized counts as zero in its width
  ([css-sizing-3 §5.2.1](https://www.w3.org/TR/css-sizing-3/#cyclic-percentage-contribution)).
  It takes a grid's items to make
  one row where the grid states one row and no more, and one column otherwise,
  so a grid with several columns and rows gets the width of its widest item.

## Lines that are only measured

A pass that measures a container whose cross size is given skips step 5: nothing
reads the sizes its items would flex to. Step 6 still runs, to find how long the
line is. The free space it justifies the line in is then what the items'
hypothetical main sizes leave, their flex basis clamped by their minimum and
maximum, not what is left of the sizes they would flex from.

## Free space with no grow factor left

Step 5 takes two passes over a line, where
[css-flexbox-1 §9.7](https://www.w3.org/TR/css-flexbox-1/#resolve-flexible-lengths)
repeats until no item is violated. The first freezes items at their bounds and
takes their factors out of the line's total. The second divides the free space
left by that total.

The first pass can freeze every growing item and leave free space: under the
default errata it divides by running totals and freezes violations of both
kinds, and a percentage minimum may resolve only once the line has a size. The
total is then 0, or what rounding left of it, and an item without a maximum would
get an infinite or a huge size. The same residue can stay where an item is left
to flex whose factor is far below the others': its share is then that factor over
the residue, negative or any fraction. `resolveFlexGrowWithoutTotal` follows the
spec: it clears the freeze marks, freezes what the sum of the violations selects
and shares the rest until nothing is violated. The second pass keeps the frozen
items at their bounds.

It runs only where all of these hold, so a line with a total to divide by keeps
its result bit for bit:

- free space is left and the total is at most what rounding can leave of it
  (the item count times the float epsilon times the line's total),
- the total is 0, or is not the sum of the factors left to flex, or no growing
  item is left unfrozen,
- some growing item that the second pass would divide for has no maximum.

The same path covers factors that add up to 0 because one is negative, which CSS
does not allow, also in a line that shrinks and has space left, and a factor that
a far larger one took with it when an item that starts frozen left the total. With
`FlexFactorSumBelowOneIgnored` off, factors below one in sum take only that
fraction of the space, as in the rest of the step. Under that erratum, the
default, the only item left to flex takes all of it, as where the residue is
exactly 0; Chromium applies the fraction.

A line with free space and no grow factor total in which no item has a factor,
the usual list, skips the first pass, which would freeze nothing.

## Size limits

The maximum is applied first and then the minimum, so a minimum above the
maximum is the size
([CSS2 §10.4](https://www.w3.org/TR/CSS2/visudet.html#min-max-widths),
[decision](../decisions/0028-minimum-wins-over-maximum.md)).

- `BoundAxis.h` bounds a size: `boundAxisWithinMinAndMax` and `boundAxis`.
  Bounding a result again does not change it.
- Line collection notes whether a limit changes the flex base size of an item
  of the line (`FlexLine::hasClampedItem`). Where none does, every item starts
  to flex from its flex base size, and step 5 resolves no limit to find that
  ([decision](../decisions/0048-flex-line-limits.md)).
- Code that reads a maximum to limit the space on offer takes
  `usedMaxDimension`, which is never below the minimum.
- Where both limits are lengths and the minimum is above the maximum,
  `minDimensionAboveMax` is the size before content is measured, even where less
  space is offered. With a percentage in either limit it only raises the limit
  on the space offered.

With the `MaxDimensionOverridesMinDimension` [erratum](errata.md) the maximum
wins wherever a size is bounded once, as upstream does.

## Walking children

Layout reads a node's children through two views.

- `getLayoutChildren` (`yoga/node/LayoutableChildren.h`): document order, with
  each `display: contents` child replaced by its own children.
- `OrderedChildren` (`yoga/algorithm/OrderedChildren.h`): the same children
  sorted by `order`, with equal values in document order. Flex layout collects
  its lines in this order. Grid auto-placement and grid lanes placement take the
  items in it
  ([css-grid-1 §6.3](https://www.w3.org/TR/css-grid-1/#order-property)), or in
  document order with the [erratum](errata.md) `GridIgnoresOrder`. Baseline
  alignment uses it too.

Grid auto-placement (`grid/AutoPlacement.cpp`) looks for the first free place for
each item. It keeps the areas in the order of their rows and drops one when every
cell of it is before the place where any later search can start. A `dense` search
starts after the last item of the same kind that needed no more room, because no
earlier place can be free. It follows 16 kinds of item
([decision](../decisions/0050-grid-areas-within-reach.md)).

Once a grid has placed its items, sizing its tracks and aligning them give the
same result in any order. An absolute child takes no place, so `order` changes
nothing in its layout.

The iterator of `getLayoutChildren` keeps the parents of the
`display: contents` subtrees it is inside in a linked stack of its own. It does
not use `getOwner()`: a clone shares its children, and their owner stays the
original node.

`OrderedChildren` is a view of the node's child vector when the children are in
order. It sorts up to 16 children in an inline array, and copies them only for
more than 16 out of order or for `display: contents`. Sorting and flattening are
separate functions in `OrderedChildren.cpp`, so a container that needs neither
does not save the registers they use, and the library holds one copy of them.

## Clones and shared children

`YGNodeClone` copies one node. The copy and the original hold the same children,
and those children stay owned by the original. A node copies the children it
does not own before it lays them out (step 5 above). What a clone sees of a
change to a child it still shares:

- The change dirties the owner's tree, never the clone. A clone keeps its cached
  results. It sees the change when it lays that node out again, which copies the
  child as it then is.
- A shared child has one set of results, those of the last layout that wrote
  them. A later layout of the original changes what the clone reads there.
- To change what a clone holds, change a copy of the child and put it in the
  clone with `YGNodeSwapChild`. That dirties the clone.

A node counts its `display: contents` children, so that a walk can take the
children as they are when the count is zero. A change to or from `contents`
counts again for the owner of the changed child only. Any other node that holds
the child counts it when the child becomes its own:

- when it copies the child, before a layout or ahead of one. A pass whose
  copies change its number of layout children starts again, since it had
  already taken that number;
- when `YGNodeInsertChild`, `YGNodeSwapChild` or `YGNodeSetChildren` gives it
  the child;
- when a node is moved: the new node owns every child and counts them.

Only a child that a node owns is taken from its count. So the count is never
below the number of its own `contents` children, and it can be above the number
of its `contents` children. A walk that reads it too high asks each child and
finds the same. Code whose result depends on holding such a child asks
`Node::holdsContentsChild`, not `hasContentsChildren`.

A copy of a node takes its count. A baseline walk can reach a node that a clone
answers from its cache, without copying its children: it uses that count, and
reads the current display, position type and alignment of the children.

`YGNodeStyleSetDisplay`, `YGNodeCopyStyle` and `Node::setStyle` report a change
of display. These are not seen:

- a display written through the reference that `Node::style()` returns;
- C++ code that gives a node a child with `Node::setOwner` alone.

## Absolute boxes below static nodes

The containing block of an absolute box is the nearest node above it that is not
`position: static` or that has `YGNodeSetAlwaysFormsContainingBlock` set, else
the root of the layout. That node lays the box out (step 11). It looks for its
boxes through the static nodes below it, also through those that answered from
their cache (`layoutAbsoluteDescendants`).

A search that finds none below a static node marks it
(`Node::hasNoAbsoluteBelow`), and later ones do not go below it. The mark goes
away when:

- the node gets dirty, as any change that dirties a node below it does;
- a child joins its list, also through `Node` in C++, which dirties nothing;
- `YGNodeSetAlwaysFormsContainingBlock` changes a node below it. That dirties
  nothing either, so the setter goes up through the owners.

A dirty node that a search meets gets no mark, and neither do those above it,
because a change below a dirty node stops there. A clone meets one when it copies
a shared child that its owner has changed.

A copy of a node takes its mark. A search copies the shared children only where
it goes, so a clone goes on sharing what is below a marked node. Why the mark is
kept this way: [decision record](../decisions/0049-absolute-search.md).

## Flex-line storage

One flex pass uses one buffer for the items of its current line
(`FlexLineItems` in `FlexLine.h`). It holds 16 items inline. A line is used up
before the next one is collected.

## Allocations

A layout of a built tree allocates nothing, except in these cases.

| Case                                 | What is allocated                                                               |
| ------------------------------------ | ------------------------------------------------------------------------------- |
| A flex line of more than 16 items    | One buffer for each flex pass                                                   |
| More than 16 children out of `order` | A copy of the children and a sort buffer, on each ordered walk                  |
| A `display: contents` child          | A stack entry for each level entered, on each walk; an ordered walk copies once |
| A grid or grid-lanes container       | Its track and item lists, on each layout                                        |
| A shared child of a cloned tree      | The child's own copy (copy-on-write)                                            |

The default grid style is built once, on first use. MSVC's debug standard library
allocates for every container object, even an empty one, so the ordinary layout
path builds no container. `tests/YGAllocationTest.cpp` holds the exact counts.

## Stack

Layout recurses once for each level of the tree. A chain of single-child
containers uses these bytes of stack per level:

| Build             | Flex  | Grid  |
| ----------------- | ----- | ----- |
| GCC 16.2, `-O2`   | 1,504 | 2,832 |
| Clang 23.1, `-O2` | 1,520 | 2,816 |
| GCC 16.2, Debug   | 2,064 | 3,440 |

MSVC was not measured. The method is in the
[study](../spikes/2026-12-21-debug-stl-allocations.md#stack-per-level).

## Hidden subtrees

A full layout zeroes the layout of a `display: none` subtree and clears the dirty
flag of every node in it (`zeroOutLayoutRecursively`). A measurement leaves the
subtree alone.

## Dirty nodes

A style setter marks its node dirty only when the value changes. So do
`YGNodeSetMeasureFunc` and `YGNodeSetMinContentMeasureFunc`
([decision](../decisions/0045-measure-func-dirty.md)). The same function set
again changes nothing, and a change of content still needs `YGNodeMarkDirty`. In
the Java and JavaScript bindings, the function that counts is the host's.
`YGNodeSetBaselineFunc` and `YGNodeSetAlwaysFormsContainingBlock` mark nothing.
`markDirtyAndPropagate` marks the node, drops its computed flex basis, and
repeats this on the owner. It stops at a node that is already dirty. So a clean
node must never have a dirty descendant.
