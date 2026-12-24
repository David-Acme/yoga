# 0041. Percentages in a min-content width count as zero

Status: Accepted, 2026-12-22 (auditor).

## Context

The walk that finds a min-content width resolved a percentage padding or margin
below a box against that box's owner width. That width is not the containing
block of the descendant. It also made a cached measurement depend on a width
its entry did not record, so a live tree differed from a fresh one in the
fit-content row, the floor of a wrapping row and the contributions of a row's
items ([study](../spikes/2026-12-22-min-content-percentages.md)).

The walk memoizes each container's min-content, padding included, and compared
the owner width of the memo within 0.0001. A width that is float residue
answered for zero.

## Options considered

- **Record the read in the cache entry.** Fresh output does not change. Lost: it
  keeps a value that no browser gives. Reopen: a browser resolves a percentage
  padding in a min-content width.
- **Count the percentage as zero**, as
  [css-sizing-3 §5.2.1](https://www.w3.org/TR/css-sizing-3/#cyclic-percentage-contribution)
  says and Chromium 159 does. Taken.
- **Keep the old value under an erratum bit.** Lost: no bit is free, and
  [0016](0016-classic-exceptions.md) does not ask `Classic` to keep the geometry
  of an experimental feature. Reopen: an application needs the old value with
  the automatic minimum size on, or `WebFlexBasis` becomes stable while users
  depend on it.
- **Compare the memo's owner width exactly and leave the padding in it.** Lost:
  a width memo would still be walked again for every new owner width.

## Decision

In a walk for a width, the percentage padding and margins of the boxes below
the sized one resolve against nothing, so they count as zero. The
items of a row sized by its contributions are treated the same.

The memo leaves out the node's own padding and border, as it did for a measured
leaf, and each read adds them at its owner width. Only a memo of a height can
depend on an owner width: it matches it exactly, and within 0.0001 under
`CacheReusesNearbySizes`, as the measurement cache does
([0031](0031-containers-exact-sizes.md)).

## Consequences

- Fresh output changes where a percentage is inside a min-content width: the
  automatic minimum size (`MinSizeUndefinedInsteadOfAuto` off), a fit-content
  row wider than its space (`FitContentRowKeepsMaxContentWidth` and
  `StretchFlexBasis` off), and, with `WebFlexBasis`, that row's contributions
  and a wrapping row's floor. The last one also runs in the default
  configuration.
- No erratum restores the old value. `Classic` reads a min-content width in one
  place only, the floor of a wrapping row under `WebFlexBasis`, an experimental
  feature, so it changes there and nowhere else.
- A memo of a width is never walked again for a new owner width.
- A flex item's max-content size still resolves such a percentage against the
  owner width, so a box whose basis is its content can be wider than its
  min-content by the padding Chromium does not count.

## Confirmation

`gentest/fixtures/YGPercentMinContentTest.html`,
`tests/YGPercentMinContentHistoryTest.cpp`, the tests of percentage padding in
`tests/YGAutoMinSizeTest.cpp` and the two min-content tests of
`tests/YGCacheReusesNearbySizesErrataTest.cpp`. The determinism hash with
`Classic` forced does not change.

That corpus does not reach the wrapping row's floor, so 2,000,000 random trees
with percentages were also laid out with `Classic` forced, on the base and with
the change:

- Those without `WebFlexBasis` lay out the same, live and fresh.
- With the floor removed from both builds, all of them lay out the same.
- Without the three errata that keep history, 67 trees differ from a fresh
  layout on the base and none with the change. 3,822 lay out differently when
  fresh.
- With all of `Classic`, 4 trees differ from a fresh layout only with the
  change. Each matches it again with `CacheReusesNearbySizes` or
  `FlexBasisKeptBetweenPasses` cleared, which keep history by design.

No test or bench row sees a memo of a width that is walked again: marking a
width walk as a read of the owner width, like a height walk, only repeats walks
and passes every test.

6,000 random flex trees with automatic minimums and with paddings and margins in
percent were laid out in Chromium 159 as well, without errata: 58 more match
than before and none is lost. The trees of the usual comparison state a minimum
of 0 on every node and draw no such percentage, so they say nothing about this
change.

## Sources

[css-sizing-3 §5.2.1](https://www.w3.org/TR/css-sizing-3/#cyclic-percentage-contribution):
a cyclic percentage in margins and paddings "is resolved against zero for
determining intrinsic size contributions". Chromium 159 and 157 agree in the
trees of the study and the fixtures.
