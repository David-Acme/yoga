# 0031. Match a container's available sizes exactly

Status: Accepted, 2026-12-22 (auditor).
[0022](0022-cache-exact-sizes.md): a node without a measure function no longer
matches available sizes within 0.0001. The rest of 0022 stands.

## Context

0022 made the sizes of a measured node exact and left containers within 0.0001.
A container asked for 89 and then for the float below 89 kept the layout of 89,
so a live tree differed from a fresh one.

## Options considered

- **Keep the tolerance for containers.** Lost: layouts depend on history.
  Reopen: exact matching costs a real application too many visits.
- **Exact, and read the errata in each comparison.** Lost: the lookup then reads
  the configuration's errata for a legacy case. It is up to 0.13% cheaper on the
  flat and nested rows and up to 0.43% dearer on the text rows. Reopen: a
  compiler that places the chosen form worse.
- **Sum the grid's track sizes as track sizing does, to remove the residue
  below.** Not taken here: it changes fresh output, also under `Classic`, so it
  needs an erratum of its own.

## Decision

Available sizes are matched exactly for every node. The erratum
`CacheReusesNearbySizes` (bit 22) keeps 0.0001. A configuration holds that
tolerance, 0 or 0.0001, next to its comparison function, so a lookup reads no
errata.

## Consequences

- `Config` grows from 56 to 64 bytes. Nodes do not change.
- One layout can ask a node for two sizes one unit in the last place apart, and
  it is now laid out for both. It happens in grid: track sizing adds the track
  sizes of an item's area, and the final layout subtracts two line offsets (62.75
  against 62.7500038). In the determinism program the output of two trees of 480
  (320 and 434) changes to that of a build that reuses no cached result.
- The benchmark scenario that resizes a root by 1/32768 now lays it out again,
  at about 16,500 instructions: one pass of the root, with its eight children
  answered from the cache. The old answer was wrong, not only cheaper
  ([decision 0019](0019-a-fix-may-cost.md)): with pixel rounding off, the root
  of that tree stayed 300 wide where a new tree is 300.000031, and at a point
  scale factor of 1 a root laid out at 100.49988 and then at 100.49996 kept a
  child 100 wide where a new tree gives 101.
- The determinism hash with errata forced to `Classic` does not change.

## Confirmation

`tests/YGCacheReusesNearbySizesErrataTest.cpp`:
`NearbyContainerSizeIsLaidOutAgain` and `TheErratumReusesNearbyContainerSize`.
The history oracle: flex, grid and extended counts fall and no seed that passed
fails.
