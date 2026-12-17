# History-independence oracle

The oracle checks one property of Yoga's layout: after any sequence of edits,
the layout of the live tree must bit-match a fresh tree built from the final
state. Each run is a seeded scenario of edits (style changes, insert, remove,
move, measure-function leaves, layout calls). At every layout the oracle
compares, for every alive node, the bit patterns of left, top, width, height,
padding, border and margin with `std::bit_cast<uint32_t>`.

It uses only Yoga's public C API (`yoga/YGNode.h` and its style, layout and
config headers). It never edits Yoga.

## Build and run

The oracle is off by default. Enable it from the top-level build:

```sh
cmake -S . -B build/oracle -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DNACAR_ORACLE=ON -DYOGA_USE_SYSTEM_GTEST=ON
cmake --build build/oracle --target nacar_oracle_run nacar_oracle_test
```

Targets:

- `nacar_oracle_test`: the GoogleTest suite.
- `nacar_oracle_run`: the runner. It prints per-class counts, failure clusters
  and minimized reproductions.
- `nacar_oracle_fuzz`: a libFuzzer target. It needs Clang and
  `-DNACAR_ORACLE_FUZZ=ON`.

CMake detects what the Yoga being built provides, by grepping its headers:

| Macro | Detected from | Effect when absent |
| --- | --- | --- |
| `NACAR_ORACLE_HAS_GRID` | `YGNodeStyleSetGridArea` | Grid properties are not generated. `--grid` and `GridPass` are unavailable (`GridPass` skips). |
| `NACAR_ORACLE_HAS_ORDER` | `YGNodeStyleSetOrder` | `Order` is not generated. |
| `NACAR_ORACLE_HAS_CSS_NORMAL` | `YGJustifyAuto` | Defaults of `JustifyContent` and `AlignContent` are `FlexStart`, as in v3.2.2. |
| `NACAR_ORACLE_HAS_GAP_VALUE` | `YGValue YGNodeStyleGetGap` | Gap is set but not read back, because the older getter returns a float. |

The same oracle runs unchanged on the v3.2.2 tag. Copy `nacar/oracle` into a
checkout of that tag, add the same top-level lines (`option(NACAR_ORACLE ...)`
and `add_subdirectory(nacar/oracle)`), and configure it the same way.

## Test suite

| Test | What it checks | Env var (default) |
| --- | --- | --- |
| `HistoryOracle.DefaultsMatchYoga` | The oracle's defaults equal the defaults Yoga reports. | none |
| `HistoryOracle.ModelAgreesWithYogaGetters` | The model's expected style equals what Yoga reads back. | `NACAR_ORACLE_CHECK_SEEDS` (200) |
| `HistoryOracle.SameSeedSameResult` | Running a seed twice gives the same fingerprint. | `NACAR_ORACLE_DETERMINISM_SEEDS` (300) |
| `HistoryOracle.FlexPass` | History independence for flex, layout and sizing properties. | `NACAR_ORACLE_SEEDS` (30000) |
| `HistoryOracle.GridPass` | History independence for grid properties. Skipped without the grid API. | `NACAR_ORACLE_GRID_SEEDS` (30000) |

The CI default of 30000 seeds per pass takes about 55 s in a Release build
on the development machine. Both passes fail on purpose when Yoga has a
history bug. A failing pass prints the first failing seed, its failure key and
a shrunk GoogleTest reproduction through `ADD_FAILURE`.

For a longer soak:

```sh
NACAR_ORACLE_SEEDS=100000 NACAR_ORACLE_GRID_SEEDS=100000 \
  build/oracle/nacar/oracle/nacar_oracle_test
```

## Runner

```sh
build/oracle/nacar/oracle/nacar_oracle_run --seeds 10000 --clusters 20
```

| Flag | Meaning |
| --- | --- |
| `--seeds N` | Seeds to run (default 1000). |
| `--first S` | First seed (default 1). |
| `--steps K` | Steps per seed (default 30). |
| `--grid` | Grid pass instead of the flex pass. |
| `--no-isolate` | Run seeds in this process. By default each seed runs in a forked child, so a sanitizer abort or signal is counted as a crash, not as a runner failure. |
| `--check-model` | Compare the model with Yoga's getters after every step. |
| `--final-layout-only` | Lay out only after the last step. A control that removes intermediate Yoga state from the comparison. |
| `--twice` | Run each seed twice. A fingerprint difference is counted as nondeterminism. |
| `--clusters N` | Print the top N failure clusters, with a shrunk reproduction for each. Use a large N for all clusters. |
| `--detail-seed S` | Print every failing step of seed S with its values. |
| `--trace-seed S` | Print the bits of every compared field at every layout of seed S. Diff two builds' traces to find the first divergence. |
| `--repro-seed S` | Print the first failure of seed S and its shrunk reproduction. |

The summary reports steps run, mismatch and non-finite steps and seeds, and
seeds that asserted, crashed, disagreed with the model or were
nondeterministic. It ends with a fingerprint: an xor-multiply fold (FNV style)
over the 32-bit pattern of every compared field, live then fresh, in step
order. Equal fingerprints mean the runs computed bit-identical layouts. Elapsed
time goes to stderr.

## Failure classes

- **mismatch**: a live node's field bits differ from the fresh tree's bits.
  Keyed by field and the operation label of the failing step. Only the first
  mismatching field of each step is keyed.
- **nonfinite**: a NaN or infinity appears on either side. Reported separately
  from mismatch, and keyed by origin:
  - `live-only`: the live tree is non-finite and the fresh tree is finite.
    This is a history-dependent NaN.
  - `fresh-only`: the reverse.
  - `both`: both trees are non-finite. Consistent, but still reported.
- **assert / crash**: Yoga threw (its assertions surface as `std::logic_error`)
  or a child process died from a signal.
- **model**: `--check-model` found a difference between the model and Yoga's
  getters. This is a bug in the oracle, not in Yoga.
- **nondeterministic**: `--twice` produced different fingerprints for a seed.

## Scenarios and the shrinker

A scenario has a scale index (1, 1.5, 2, 2.625 or 3), a root entropy, a list
of steps and a list of dropped style settings. Each step has an operation
(restyle, add, remeasure, move, remove or none), a target, a destination,
entropy, and raw width and height for the layout. `generate(seed, grid, steps)`
builds a scenario from a seed. `decode(bytes)` builds one from fuzzer input.

The planner numbers every droppable style setting (every flex or grid property
set, excluding track counts and track values) in emission order. A dropped
setting is still drawn from the random stream, so numbering and later choices
do not move.

`shrink()` in `src/Shrink.cpp` turns a failing scenario into a smaller one
that still fails with the same first key (kind plus key). It repeats these
phases until nothing changes:

1. Truncate the scenario after the first failing step.
2. Remove chunks of steps, delta-debugging style: try chunks of the list,
   halving the chunk size when no chunk can go.
3. Zero each step's fields (target, destination, entropy, width, height,
   direction) where the failure survives. Zero the scale and the root entropy
   the same way.
4. Drop style settings: try dropping windows of droppable setting ordinals,
   from the whole range down to single settings, and keep each drop that still
   fails.

Every candidate is re-run through the full engine, so the final scenario is
verified to fail with the same key.

The printed test is a separate artifact. The engine verifies the scenario, not the
text printed from it. Ten v3.2.2 non-finite repros do not fail when compiled alone;
see `findings.md`.

The printed reproduction (`src/Repro.cpp`) is one GoogleTest `TEST`. It holds
the live edits as Yoga calls, then the fresh tree built from the final model,
then `expectSameLayout` and `expectFiniteLayout` checks for every alive node.
Default-valued settings of the fresh tree are left out. It compiles against
Yoga alone, without the runner.

## Source layout

- `src/Random.h`: SplitMix64, the only randomness source.
- `src/Properties.*`: the property table. Each property has a default, a random
  value generator, a setter, a getter and a printed form.
- `src/Model.*`: the expected tree state and the planner that turns steps into
  edits, including the setting ordinals.
- `src/Scenario.*`: scenario generation and decoding.
- `src/Engine.*`: runs a scenario against a live tree, builds the fresh tree,
  compares them and records the fingerprint.
- `src/Shrink.*`, `src/Repro.*`: the shrinker and the reproduction printer.
- `src/Cli.cpp`: the runner. `test/HistoryTest.cpp`: the GoogleTest suite.
  `fuzz/FuzzOracle.cpp`: the libFuzzer entry point.
