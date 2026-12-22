# Investigate a failing oracle seed

The oracle reports a seed whose live tree differs from a fresh tree. This guide
takes you from the number to a small test. How the oracle works is in its
[README](../../oracle/README.md).

[Build with `NACAR_ORACLE=ON`](../reference/build.md), then:

```sh
RUN=build/check/nacar/oracle/nacar_oracle_run
```

Add `--grid` to every command for a seed of the grid pass, and `--grid-lanes`
for a seed of its [grid lanes](../../oracle/README.md#grid-lanes) share. For a
seed of the extended pass, only `--repro-seed` works, with `--pass extended`,
and with `--history-errata` when the seed failed in the run that draws every
erratum.

## 1. Find the seeds

```sh
$RUN --seeds 10000 --per-seed --magnitudes
```

`--per-seed` prints one line per seed. `--magnitudes` says whether a difference
moves a pixel.

## 2. Look at one seed

```sh
$RUN --detail-seed 90     # the failing steps and fields
$RUN --trace-seed 90      # every compared field at every layout
```

## 3. Shrink it

```sh
$RUN --repro-seed 90
```

It prints a GoogleTest with the live edits and the fresh tree of the same state.
For a flex, grid or grid lanes seed you can keep only what a change introduced:

```sh
$RUN --repro-seed 90 --against /path/to/base/nacar_oracle_run
```

The shrinker then keeps a reduction only if the base build still passes. If the
seed also fails on the base, it says so.

A seed is one scenario. Check that the printed test fails on its own before you
use it: some printed tests do not reproduce what the engine found (see
[the findings](../spikes/2026-12-17-oracle-findings.md#repros-that-do-not-reproduce-standalone)).

## 4. Find the cause

- Compare the first differing field with what the node keeps between layouts,
  see [measurement cache](../reference/measurement-cache.md) and
  [rounding](../reference/rounding.md).
- Change one mechanism in a scratch copy, rebuild, and run the same seeds. This
  is how the [root cause study](../spikes/2026-12-17-oracle-root-causes.md)
  ranked causes.
- Check the [known causes](../plans/2026-12-21-roadmap.md) first.

## 5. Fix it

Commit the failing test first. A fix lowers the baseline files in the same
commit, see [decision 0005](../decisions/0005-oracle-ratchets.md).
