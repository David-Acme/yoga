# Experiments

Changes that were measured and not merged. Read this before you propose one of
them again. Collected on 2026-12-21.

Unless a section says otherwise, the figures come from a study of the layout core
on the branch `arch` (`30d2be5b`), which is not merged or published. The
prototype commits and its scripts are not in this repository. The method is the
[45-scenario matrix](../reference/benchmark.md#scenarios) under cachegrind,
against the base named, with the oracle's flex and grid passes and the
determinism hash as checks. "Sum" is the instructions of all 45 rows. Release
means `-O2`. The sum for the base `6a022db7` is 983,603,493 instructions.

```sh
python3 nacar/bench/run_scenarios.py scenarios --bench <nacar-bench> --repeat 2 --out <dir>
python3 nacar/bench/run_scenarios.py compare --base <base dir> --head <head dir>
```

## Four measurement cache entries

- Question: do four entries do as well as eight, and save 112 bytes a node?
- Base: `6a022db7`. Method: `MaxCachedMeasurements` from 8 to 4, then the matrix.
- Before and after: sum +26.457%. `nested-10000 leaf-style` +695.3%, its
  allocations 120 to 4,110. Both oracle fingerprints changed. Two upstream event
  tests failed. `LayoutResults` 396 to 284 bytes, `Node` 688 to 576.
- Verdict: rejected. The ring size is visible in layout results.
- Try again: only with a change that the oracle shows keeps results and measure
  calls ([performance plan](2026-12-17-perf-plan.md#ranked-plan)). Moving entries
  3 to 8 to an overflow block keeps the ring and is
  [still open](../plans/2026-12-21-roadmap.md).

## Cache key snapping

- Question: does comparing cache keys on a 1/64 px grid make live equal fresh?
- Base: `6a022db7`. Method: the six float key comparisons compare
  `round(x * 64)`; hit counters added; scratch copy.
- Before and after: hits 1,213,998 to 1,213,998. Sum +1.834%. No layout hash
  changed.
- Verdict: rejected. It is looser than the 0.0001 tolerance, not exact: two
  owners 0.0078 px apart fall in one cell.
- Try again: not as a tolerance. Exact keys need an exact integer layout unit.

## Exact input snapping

- Question: does snapping the four input sizes to 1/64 px make live equal fresh?
- Base: `6a022db7`. Method: snap the available and owner sizes on entry to
  `calculateLayoutInternal`; oracle, 10000 seeds
  (`nacar_oracle_run --seeds 10000 --per-seed`, and with `--grid`); then the
  matrix.
- Before and after (default errata): flex mismatch steps and seeds 14,334 / 3,530
  to 13,480 / 3,318; grid 14,929 / 3,744 to 13,945 / 3,491. 20 flex and 30 grid
  seeds that passed now fail, with differences up to 19.4 px. Sum +5.418%. The
  determinism hash changed.
- Verdict: rejected. It does not reach zero and it adds new failures.
- Try again: as fixed-point layout units, not as snapping. That needs a
  prototype, the owner's acceptance of changed results, and a trace of where live
  and fresh diverge in the failing seeds.

## Style value memo, four groups (v0)

- Question: does keeping resolved dimensions, basis, grow and shrink on the node
  save instructions?
- Base: `6a022db7`. Method: a lazy per-group memo, cleared when the node is
  dirtied; the matrix.
- Before and after: sum -5.489%, `nested-10000 full` -10.90%. Three flat `full`
  rows +1.49%. `Node` 688 to 728 bytes.
- Verdict: rejected by the [0.1% gate](../decisions/0006-instruction-counts-as-the-performance-gate.md).
- Try again: when the flat-tree cost is found and removed (it was not profiled),
  and the owner accepts a larger `Node`.

## Style value memo, dimensions only (v1 and v2)

- Question: does keeping only the processed dimensions avoid the flat-tree cost?
- Base: `6a022db7`. Method: as v0 with one group. v2 sets the flag only on clean
  nodes.
- Before and after: v1 sum -3.365%, three flat `full` rows +0.116%, `Node` 688.
  v2 sum -0.892%, 27 rows above +0.1%.
- Verdict: both rejected by the gate.
- Try again: v1 only if the owner accepts the three rows. A third design,
  computing the dimensions in the style setters, passed the gate on `4e024b50`
  (sum -3.371%, no row above +0.1%, instruction cache misses +17.4%). It is not
  merged.

## Link-time optimisation and `-O3`

- Question: do LTO and `-O3` lower instructions together?
- Base: `6a022db7`. Method: four `RelWithDebInfo` builds that set
  `CMAKE_CXX_FLAGS_RELWITHDEBINFO="-O<n> -DNDEBUG"`, with and without
  `-flto`; then the matrix.

| Build      | Sum against `-O2` | Linked text |
| ---------- | ----------------- | ----------- |
| `-O3`      | -5.101%           | +31.6%      |
| LTO, `-O2` | -2.348%           | -17.5%      |
| LTO, `-O3` | +1.485%           | -25.5%      |

- `flat-10000 leaf-size` is +1.057% with LTO at `-O2`, and +10.264% with LTO at
  `-O3` against `-O3`.
- Verdict: LTO with `-O3` rejected: 6.940% more instructions than `-O3` alone.
  `-O3` alone is not the default because of its size. LTO at `-O2` is undecided.
- Try again: LTO with `-O3` after the cause is profiled.

## Inline `processFlexBasis`

- Question: does inlining it with the other hot accessors help?
- Base: `6a022db7`. Method: move the body into `Node.h`; the matrix.
- Before and after: alone, sum +0.291%. With the other four, -1.772%; the four
  without it, -2.712%.
- Verdict: rejected. The other four are merged (`df236e98`).
- Try again: no condition recorded.

## Flex-line buffer that stores its size

- Question: can the line buffer keep its size as a member and use `push_back`?
- Base: `6a022db7`. Source: the
  [memory baseline](2026-12-17-memory-baseline.md#item-0-flex-line-items-commit-71bb0cbc).
- Before and after: flat rows +0.15%.
- Verdict: rejected. The merged buffer keeps a local count.
- Try again: no condition recorded.

## Child iterators without a `std::forward_list` of their own

- Question: can the layout child iterator stop allocating under MSVC Debug
  without costing instructions?
- Base: `1959db36`. Method: an optional list and a climb through the owners, each
  with and without the two inlining attributes; then the matrix.
- Verdict: rejected. Every variant fails rows of the 0.1% gate, and the climb is
  also wrong for shared children. Figures are in
  [the study](2026-12-21-debug-stl-allocations.md#iterator-designs).
- Try again: the optional list, if a later compiler passes the gate with it. The
  climb, only if clones stop sharing children.

## Rejected without a measurement

From the [performance plan](2026-12-17-perf-plan.md#ranked-plan):

- Rounding in `float` instead of `double`: results would change.
- Incremental sums in the flat loop: the summation order changes, so results do.
