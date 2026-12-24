# Measurement cache

What a node keeps between calls, and when it reuses it. The code is in
`yoga/node/LayoutResults.h`, `yoga/algorithm/Cache.cpp`, `Cache.h` and
`calculateLayoutInternal`.

## Entries

Each node has two stores:

- one layout entry, `cachedLayout`, written by a full layout;
- a ring of eight measurement entries, `cachedMeasurements`, written by
  measurements.

An entry holds the available width and height, the sizing mode of each, the
owner width and height, the computed size, and one byte, `reuse`, that says what
the result depends on. It takes 28 bytes, and the last one is unused.

| Bit | Name                          | Meaning                                                                                    |
| --- | ----------------------------- | ------------------------------------------------------------------------------------------ |
| 0   | `kDefiniteForPercentages`     | A value: the children's percentage heights resolved against the height                     |
| 1   | `kDefiniteForFlexBases`       | A value: the same for their flex bases ([percentage flex bases](percentage-flex-basis.md)) |
| 2   | `kReadsOwnerWidth`            | The result depends on the owner's width                                                    |
| 3   | `kReadsOwnerHeight`           | The result depends on the owner's height                                                   |
| 4   | `kReadsDefiniteness`          | The result depends on bit 0: the node has children                                         |
| 5   | `kReadsFlexBasisDefiniteness` | The result depends on bit 1                                                                |
| 6   | `kAnswersOnlyItsRequest`      | The result answers only the request it was stored for                                      |
| 7   | unused                        |                                                                                            |

A node keeps the byte of its next entry as the visit runs, and the entry takes
a copy, so neither the store nor a hit reads a style to build it:

- the node's own style, for a margin, padding, size or limit that resolves
  against the owner. `Style` keeps this up to date as it is set
  (`Style::ownerReads`);
- whether the node has children;
- what the visit found: the limits of its flex items and a measured size that a
  limit moved, both below.

Bits 1 and 5 outlast the visit: a later request that the cache answers needs
them too. Bit 1 is found only where something reads it. A request for a node
with children settles it at once where that costs nothing: the height is not
exact, or the node is the root of the calculation. Otherwise the request records
whether the owner has to be asked, and `isHeightDefiniteForFlexBases` finds the
value on the first read: a percentage basis in a column, an item of the node, or
an entry with bit 5.

This holds because whatever could change the answer drops the entry. Changing a
style or the children dirties the node, and a dirty node drops its entries. A
clone copies the entries with the results they describe.

When the ring is full, the next stored result of either kind resets its count
to 0. All eight entries are then dropped.

A reused layout also sets the node's margins, borders and paddings, as
[layout edges](layout-edges.md) says.

## When the whole cache is dropped

A node's cache is stale when one of these is true (`isCacheStale`):

- the node is dirty and has not been visited in this generation;
- the direction inherited from the owner changed;
- the configuration of the node, or of a node below it, changed after the cache
  was computed, see [changed configurations](#changed-configurations).

## Changed configurations

A setter that changes what layout reads counts once in a count of the process,
if a layout has read that configuration since its last count: errata, point
scale factor, experimental features and web defaults. The context, the logger
and the clone function are not read by layout. A configuration set up before its
first use, as for a new node, counts nothing.

Each cached layout keeps the count at which it was computed or checked
(`LayoutResults::configVersion`). While it is the current count, there is
nothing to check. After another count, the cache answers only if no
configuration at or below the node changed since: the check reads the subtree,
and the nodes that the tree owns keep its answer, so a tree is checked once per
change. A node shared with another tree is only read. A `display: contents`
node below another has no layout, so its configuration is not read, and a
hidden subtree keeps no cache. A layout that starts below the root and finds a
change clears the stamps of the nodes above, which have not seen it.

`YGNodeSetConfig` with an equal configuration keeps the cache, unless the old
one changed after the cache was computed. The web defaults that a node takes
when it is made, its flex direction and align content, stay. Why:
[decision record](../decisions/0036-config-changes.md).

## Matching

Two sizes are **the same** when they are equal or both undefined.

An entry is a candidate when its sizing modes are those of the request. Then
`reuse` says which owner sizes must be the same too:

- bits 2 to 6 clear: the entry holds for any owner size;
- bit 2 or 3: that owner size must be the same;
- bit 4: whether the height was definite must match bit 0;
- bit 5: whether it was definite to flex bases must match bit 1;
- bit 6: the request must be the one that was stored.

| Node                       | Full layout                                            | Measurement                                        |
| -------------------------- | ------------------------------------------------------ | -------------------------------------------------- |
| Without a measure function | The layout entry, with equal modes and available sizes | A ring entry, with equal modes and available sizes |
| With a measure function    | A compatible layout entry or ring entry                | The same                                           |

For a node without a measure function, "equal" available sizes are the same
sizes.

### Items of a flex container

Under `FlexItemPercentMinMaxAgainstContainerOwner` ([bit 7](errata.md), on by
default) a flex container resolves the main-axis limits of its items against its
own owner. Its entry then also depends on an owner size when an item that is
neither absolute nor `display: none` reads it:

- a percentage minimum or maximum on the main axis;
- a percentage size on the main axis, without
  `MinSizeUndefinedInsteadOfAuto`, which the automatic minimum reads;
- percentage padding on a `content-box` item with a minimum or maximum on the
  main axis. This reads the owner width, also in a column.

### Measured nodes

"Compatible" (`canUseCachedMeasurement`) means that for each axis one of these
holds:

- the mode is the same, and the available size is the same;
- the request is `StretchFit`, and its size minus the margin is within 0.0001 of
  the computed size;
- the request is `FitContent`, the entry was measured with no bound or a larger
  one, and the computed size is no more than 0.0001 above the size minus the
  margin.

The 0.0001 of the last two rules is for float residue inside one layout, such as
padding added and subtracted again. A request for 10.0100021 then meets a
computed 10.0100002, which pixel rounding would turn into 10.02. It is the
general threshold of `inexactEquals`, inherited from upstream, not a bound
derived from the residue. From 1024 up, two floats are more than 0.0001 apart,
so the tolerance covers no residue there.

The last two rules read the computed size as the size the content needed. An
entry of a measured node answers only the request it was taken for when that is
not so: a minimum or maximum moved the size, or the width is above the one
offered. A height above the one offered, with no limit, keeps the rules.

`YGNodeCanUseCachedMeasurement`, which is deprecated, takes no entry and applies
the rules to whatever it is given.

### Under `CacheReusesNearbySizes`

With the erratum `CacheReusesNearbySizes` (bit 22, part of `Classic` and `All`):

- the first rule compares the two available sizes after rounding them to the
  pixel grid, or within 0.0001 when the point scale factor is 0, so a
  measurement taken up to a pixel away can be reused;
- owner sizes, and the available sizes of a node without a measure function, may
  differ by less than 0.0001;
- an entry does not depend on the limits of its items, and a size that a limit
  moved does not tie it to its request.

A configuration holds what its errata select, the comparison function of a
measured node and the tolerance of the other comparisons (0 or 0.0001), so no
lookup reads the errata.

## What a measurement leaves behind

A measurement writes the size of every node it visits, and a layout that the
cache answers visits none of the nodes below. Their `measuredDimension` is then
that of whichever measurement came last. So code that reads the size of a node it
has not just laid out takes its `rawDimension`, which only a layout writes, as
the placement of an absolute child in a static parent does
(`layoutAbsoluteDescendants`). The size in `cachedLayout` is not enough: it goes
away when the layout may not answer again, also between two absolute children of
one parent.

`calculateBaseline` does not do this yet. It reads the heights and positions below
an aligned item as they were left, so an item aligned by its baseline can stand at
another place in an edited tree than in a new one.

## A child replaced by `YGNodeSwapChild`

The parent is marked dirty unless the new child lays out as the replaced one
(`Node::laysOutAs`). A clean node put in its own place does. Another node does
when all of this holds:

- both are clean;
- both carry the same number, and it is not 0. `YGNodeClone` numbers a clean
  node and its copy, and dirtying a node takes its number away, so a new node, a
  changed one and the copy of a dirty one have none. A change of
  `alwaysFormsContainingBlock` takes away the numbers of the nodes above. The
  number has 32 bits:
  after 4,294,967,295 numbered nodes it repeats. Two threads may clone one node
  at once: the number is stored with release order and read with acquire order,
  so a thread that sees the other's number also sees the count behind it, and
  both copies get the same one;
- no layout of any tree has ended since the number was given. A layout can leave
  other results in a clean node: other constraints, or the pixel rounding of a
  subtree that only moved;
- both have the same node type, context, measure, min-content measure and
  baseline functions and `alwaysFormsContainingBlock`, which can be set without
  dirtying a node.

So a tree cloned child by child, as `YogaNode.cloneWithChildren` does in the Java
binding, keeps its cache. Below the new child, a changed context or function must
be followed by `YGNodeMarkDirty`, as after changing it in place. Why this
condition: [decision record](../decisions/0018-swap-child-and-the-cache.md).

## The list set by `YGNodeSetChildren`

The parent is marked dirty unless the new list has as many children as the old
one and each child lays out as the one at its index, with the conditions above.
So setting the same clean list again, or a clone of each child, keeps the cache.
A child of the list that this node owns stays as it is. A child that only this
node owned and that is not in the list is taken out as by `YGNodeRemoveChild`.
Why: [decision record](../decisions/0037-set-children.md).

The call takes time linear in the two lists. A node listed twice is a fatal
error, raised after the list is set with each node once
([decision record](../decisions/0044-set-children-linear.md)).

## Other values kept between layouts

- `computedFlexBasis`. Dirtying the node drops it. A later layout can otherwise
  keep it (`computeFlexBasisForChild` in `FlexBasis.h`).
- The min-content sizes, tagged with the generation that computed them. They
  leave out the node's own padding and border, which each read adds at its own
  owner width, so a width serves any owner width. A height that read the width
  its owner gives the node serves that owner width only, exactly, and within
  0.0001 under `CacheReusesNearbySizes`.
- The public layout of a subtree that rounding skips. It is what a new pass
  would write, see [rounding](rounding.md).

## Known limit

A reused result can differ from what a fresh layout computes:

- for a node with a measure function, a `StretchFit` or `FitContent` request
  that is not the computed size but within 0.0001 of it gets the computed size;
- the two rules assume a measure function that gives the same result for any
  bound that result fits, and the same result for a size whatever the mode. One
  that does not gets the cached answer;
- some values outlive the input they came from.

The [oracle](../../oracle/README.md) counts these cases. The causes found so far
are in the [root cause study](../spikes/2026-12-17-oracle-root-causes.md), and
the open work is in [plans](../plans/2026-12-21-roadmap.md).
