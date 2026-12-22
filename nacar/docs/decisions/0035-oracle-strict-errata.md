# 0035. The oracle compares only layouts that must not depend on history

Status: Accepted, 2026-12-22 (auditor).

## Context

The extended pass of the [oracle](../../oracle/README.md) lays out random trees
whose configs draw random errata, and compares each with a new tree. Three
errata keep, on purpose, a layout that depends on earlier ones:
`PixelGridRoundingFeedsLayout`, `CacheReusesNearbySizes` and
`FlexBasisKeptBetweenPasses`. Most of the failing seeds came from the first two,
so a new defect of a few seeds looked like noise
([study](../spikes/2026-12-22-remaining-seeds.md#how-the-extended-pass-should-report)).
The mask of the drawn errata was a number written by hand, to be widened for
each new flag. It missed `FlexBasisKeptBetweenPasses`.

The grid pass drew no grid lanes, so no history check ran
`GridLanesLayout.cpp`.

## Decision

- One constant, `HISTORY_ERRATA` in `nacar/oracle/src/Model.h`, names the three
  errata. The mask is every flag that `YGErrataToString` names, so a new erratum
  is drawn without an edit.
- The extended pass draws the mask without the three and compares as before.
- A second test runs the same seeds with every erratum. It fails on a throw, a
  crash, a non-finite value, a dirty node, a changed original of a clone, a
  container that misses the overflow of an item or a rounding failure. It
  prints its mismatches, grid rule steps and overflow steps and does not
  compare them.
- Grid lanes are a share of the grid pass with seeds, a test and an exact
  baseline of their own, so the plain grid trees do not change.

## Consequences

- A mismatch of the extended pass is a defect.
- A new erratum that keeps a result between layouts must be added to
  `HISTORY_ERRATA`. Until then the extended pass fails on it.
- The extended seeds run twice.
- A failure of grid lanes shows in its own baseline, never under the count of
  plain grids.

## Options considered

- **One pass that marks the seeds that drew one of the three.** Lost: a seed
  draws three configs, so only one seed in 64 drew neither of the first two, and
  almost none would be compared. It would be reopened if a seed drew its errata
  once.
- **A ceiling on the mixed count, as before.** Lost: a fix and a new defect
  cancel out.
- **Never drawing the three.** Lost: nothing would run the old behaviours on
  random trees.
- **The mask as `YGErrataAll` less the three.** Lost: it draws bits that are no
  erratum, and says nothing about which errata exist. It would be reopened if a
  flag had no name.
- **Turn some plain grid seeds into grid lanes.** Lost: plain grids would lose
  coverage, and every grid count would move.
- **One baseline for plain grid and grid lanes.** Lost: a new failure of one
  could be paid with a fix of the other.

## Confirmation

In `nacar/oracle/test/HistoryTest.cpp`:
`ExtendedRunDrawsEveryErratumButTheHistoryOnes`,
`HistoryRunDrawsEveryErratum`, `ExtendedPass`, `ExtendedHistoryErrataPass` and
`GridLanesPass`.

## Sources

- [Study of the remaining seeds](../spikes/2026-12-22-remaining-seeds.md).
- [Decision 0005](0005-oracle-ratchets.md), the ratchets.
