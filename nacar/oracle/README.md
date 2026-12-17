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

## CI gate

CI runs the gate in the ON configuration with the same flags as the upstream
build (`-ffp-contract=off`), then selects the oracle label:

```sh
cmake -S . -B build/oracle -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  "-DCMAKE_C_FLAGS=-ffp-contract=off" "-DCMAKE_CXX_FLAGS=-ffp-contract=off" \
  -DNACAR_ORACLE=ON
cmake --build build/oracle
ctest --test-dir build/oracle -L oracle -j 2 --output-on-failure --no-tests=error
```

The `oracle` label covers every test except `HistoryOracle.GridPass`. On the
development machine (loaded), the gate took 68 s in GCC 16 Debug and 100 s in
Clang 23 Debug. The Clang run is close to the two-minute budget, so a longer
flex pass needs a new baseline and a timing check first.

## Test suite

| Test | In the gate | What it checks | Seeds |
| --- | --- | --- | --- |
| `HistoryOracle.DefaultsMatchYoga` | yes | The oracle's defaults equal the defaults Yoga reports. | none |
| `HistoryOracle.ModelAgreesWithYogaGetters` | yes | The model's expected style equals what Yoga reads back. | `NACAR_ORACLE_CHECK_SEEDS` (200) |
| `HistoryOracle.SameSeedSameResult` | yes | Running a seed twice gives the same fingerprint. | `NACAR_ORACLE_DETERMINISM_SEEDS` (300) |
| `HistoryOracle.FlexPass` | yes | The flex counts equal the committed baseline exactly. | 10000, from `flex-baseline.txt` |
| `HistoryOracle.GridPass` | no | Grid history independence, zero failures expected. Skipped without the grid API. | `NACAR_ORACLE_GRID_SEEDS` (10000) |

### The flex ratchet

`FlexPass` compares five counts and a fingerprint with
`nacar/oracle/flex-baseline.txt`: mismatch steps, mismatch seeds, non-finite
steps, non-finite seeds, and the fingerprint over every compared bit. The seed
count and the steps come from the baseline, so the counts only mean something
at the recorded values.

Any difference fails the test, higher or lower. The message names the count,
its baseline value and the measured value, and it states that a fix must lower
the baseline in the same commit. The failure also prints the first failing seed
with a shrunk reproduction.

A fix that lowers a count updates the baseline in the same commit. Recount with
the runner, then copy the counts into the file:

```sh
build/oracle/nacar/oracle/nacar_oracle_run --seeds 10000 --no-isolate
```

A higher count is a regression. Do not raise the baseline to make the gate pass.

For a longer soak, use the runner, which is not part of the gate:

```sh
build/oracle/nacar/oracle/nacar_oracle_run --seeds 100000 --clusters 20
```

### Why GridPass is not in the gate

`GridPass` runs (`ctest -R HistoryOracle.GridPass`) but has no `oracle` label.
Its grid fingerprint differs between GCC 16 and Clang 23 at 10000 seeds: GCC
gives `716e008103ea6300` and Clang gives `b43b89e6a9782b80`. An exact baseline
cannot hold across toolchains, and CI builds with one compiler, so the
divergence has to be fixed first. The grid pass also has real mismatches
(14913 steps at 10000 seeds on GCC), so it fails until Yoga's grid layout
matches.

To re-enable it, in this order:

1. Fix the Yoga grid divergence, so GCC and Clang produce the same grid fingerprint.
2. Add `nacar/oracle/grid-baseline.txt` with the grid counts, and make
   `GridPass` an exact ratchet the same way as `FlexPass`.
3. Move the `oracle` label to `GridPass` in `nacar/oracle/CMakeLists.txt`.

### CMake notes

`gtest_discover_tests` takes `TEST_FILTER` from CMake 3.22, so the oracle's
labels need that version or newer. The top-level `cmake_minimum_required` is
still 3.13. `enable_testing()` runs only when `NACAR_ORACLE=ON`, so the default
build is unchanged.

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
