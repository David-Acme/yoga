# 0022. Reuse a leaf result only for the sizes it was computed for

Status: Accepted, 2026-12-22 (auditor).
[A later record](0031-containers-exact-sizes.md) replaces its consequence about
nodes without a measure function.

## Context

A node with a measure function reused a cached result for a size near the one it
was computed for, so a live tree differed from a fresh one:

- available sizes were the same if they rounded to the same pixel: a node
  measured at width 2 was reused at width 2.0273;
- an owner size within 0.0001 of the cached one reused it, also where a
  percentage turns the difference into another padding or limit.

Browsers measure text at the width it gets.

Changing this also alters fresh layouts, because a single layout can ask for one
node at two close sizes. In the determinism program 4 trees of 480 change (81,
254, 440 and 464). The new outputs of 254, 440 and 464 are those of a build that
reuses no cached result. In tree 81, a node with a measure function keeps a
height of 16.0572052, the height it is given, not the 16 of an earlier
measurement, and pixel rounding then gives 16.666666.

## Options considered

- **Keep the old comparisons.** Lost: layouts depend on history. Reopen if
  measuring at exact sizes costs a user too many measure calls.
- **Compare exactly, with no erratum.** Lost: it changes fresh layouts, and the
  [errata policy](0003-errata-policy.md) keeps the old behaviour available.
  Reopen: no.
- **Compare the computed size exactly too, in the `StretchFit` and `FitContent`
  rules.** Lost: these requests are often the computed size plus or minus float
  residue. Two tests of fresh layouts failed: one counted a second measurement,
  and one got 10.02 for 10.01 after pixel rounding. Reopen if sizes are computed
  without residue.
- **Allow the residue only for entries of the current layout.** Lost: oracle
  counts as with the tolerance everywhere, for more state and code.
- **Allow a few units in the last place in place of 0.0001.** Lost for now: the
  oracle barely moves, the number of units would be a guess, and a larger
  residue would show in fresh layouts. Reopen with a proven bound on the
  residue. The [study](../spikes/2026-12-21-cache-residue-tolerance.md) has the
  figures of these three.
- **Read the errata in the size comparison, or once per node visit.** Lost: the
  default comparison paid for the legacy one. The shortest form, one function
  with one test per lookup, took 4% more cycles than the chosen one on text
  trees whose root is resized. See the
  [measured variants](../spikes/2026-12-21-cache-comparison-variants.md). Reopen
  if a compiler or a new design makes the test free.

## Decision

The default configuration compares available sizes and owner sizes exactly. The
`StretchFit` and `FitContent` rules keep their 0.0001 tolerance on the computed
size. The erratum `CacheReusesNearbySizes`, bit 22, restores the old
comparisons. It is part of `Classic` and `All`. A configuration holds the
comparison function that its errata select. The owner size comparison reads the
errata itself.

## Consequences

- A live tree no longer keeps a leaf result taken at another available size or
  owner size.
- A live tree can still keep a computed size less than 0.0001 from the request.
- `Classic` layouts do not change.
- Each configuration is one pointer larger. Nodes do not change.
- The library holds two copies of the comparison.
- The owner size comparison costs about four instructions for each mismatch
  when a style has a percentage: 0.35% on a tree where every leaf has a
  percentage padding and the root width changes, which no benchmark scenario
  has. See the [measured variants](../spikes/2026-12-21-cache-comparison-variants.md).
- A node without a measure function still matches available sizes within 0.0001.
  The [layout core refactor](../plans/2026-12-21-layout-core-refactor.md)
  replaces that lookup.
- The old reuse sometimes hid stale margins and paddings on cached layouts.
  [Decision 0020](0020-edges-on-cached-layouts.md) fixes those, so no oracle
  seed that passed fails.
- On trees without a measure function GCC emits up to 0.16% more instructions,
  because it splits `calculateLayoutImpl` in another place. The cycles do not
  tell the two builds apart: +0.3% ± 0.3 over 160 pairs of links on the row that
  moved most.

## Confirmation

- `tests/YGCacheReusesNearbySizesErrataTest.cpp`,
  `CacheTest.pixelGridRoundingMakesSubPixelSpecsEquivalent` and the two
  `ResidueTolerance` tests of `CacheTest`.
- The history oracle baselines in `nacar/oracle/`.
- The determinism hash with errata forced to `Classic` does not change.
- The [measurement cache reference](../reference/measurement-cache.md).
