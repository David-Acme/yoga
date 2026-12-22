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

| Macro                         | Detected from               | Effect when absent                                                                             |
| ----------------------------- | --------------------------- | ---------------------------------------------------------------------------------------------- |
| `NACAR_ORACLE_HAS_GRID`       | `YGNodeStyleSetGridArea`    | Grid properties are not generated. `--grid` and `GridPass` are unavailable (`GridPass` skips). |
| `NACAR_ORACLE_HAS_ORDER`      | `YGNodeStyleSetOrder`       | `Order` is not generated.                                                                      |
| `NACAR_ORACLE_HAS_CSS_NORMAL` | `YGJustifyAuto`             | Defaults of `JustifyContent` and `AlignContent` are `FlexStart`, as in v3.2.2.                 |
| `NACAR_ORACLE_HAS_GAP_VALUE`  | `YGValue YGNodeStyleGetGap` | Gap is set but not read back, because the older getter returns a float.                        |
| `NACAR_ORACLE_HAS_EXTENDED`   | `YGNodeClone`, `YGNodeSetNodeType`, `YGConfigSetErrata` | `--pass extended` exits 2 and `ExtendedPass` skips. |

The same oracle runs unchanged on the v3.2.2 tag. Copy `nacar/oracle` into a
checkout of that tag, add the same top-level lines (`option(NACAR_ORACLE ...)`
and `add_subdirectory(nacar/oracle)`), and configure it the same way.

## CI gate

CI builds the gate under GCC and under Clang, both in Debug, with the same
flags as the upstream build (`-ffp-contract=off`), then selects the oracle
label:

```sh
cmake -S . -B build/oracle -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ \
  "-DCMAKE_C_FLAGS=-ffp-contract=off" "-DCMAKE_CXX_FLAGS=-ffp-contract=off" \
  -DNACAR_ORACLE=ON
cmake --build build/oracle
ctest --test-dir build/oracle -L oracle -j 2 --output-on-failure --no-tests=error
```

The `oracle` label covers every test in the file. Measured on a loaded
machine with `-j 2`: GCC 16.2 Debug took 142 s wall
(FlexPass 119.6 s, GridPass 142.2 s), and Clang 23.1 Debug took 152 s wall
(FlexPass 121.9 s, GridPass 151.0 s). Each test's timeout is 600 s, almost four
times the slowest Clang Debug time.

## Test suite

| Test                                       | In the gate | What it checks                                                                      | Seeds                                  |
| ------------------------------------------ | ----------- | ----------------------------------------------------------------------------------- | -------------------------------------- |
| `HistoryOracle.DefaultsMatchYoga`          | yes         | The oracle's defaults equal the defaults Yoga reports.                              | none                                   |
| `HistoryOracle.ModelAgreesWithYogaGetters` | yes         | The model's expected style equals what Yoga reads back.                             | `NACAR_ORACLE_CHECK_SEEDS` (200)       |
| `HistoryOracle.SameSeedSameResult`         | yes         | Running a seed twice gives the same fingerprint.                                    | `NACAR_ORACLE_DETERMINISM_SEEDS` (300) |
| `HistoryOracle.FlexPass`                   | yes         | The flex counts equal the committed baseline exactly.                               | 10000, from `flex-baseline.txt`        |
| `HistoryOracle.GridPass`                   | yes         | The grid counts equal the committed baseline exactly. Skipped without the grid API. | 10000, from `grid-baseline.txt`        |
| `HistoryOracle.ExtendedPass`               | yes         | Each extended class's steps and seeds do not rise above the baseline. Skipped without the extended APIs. | 10000, from `extended-baseline.txt` |
| `HistoryOracle.ExtendedScenarioRoundTripsThroughText` | yes | An extended scenario survives serialize and deserialize. | none |
| `HistoryOracle.DepthPass` | yes | With depth edits and 3D layouts, no depth or z of the live tree differs from a fresh tree. Skipped without the depth API. | 1000 each of flex, grid and extended |

`nacar_oracle_run --depth` adds the same to a run of any pass: it edits depth
styles, lays out in 3D, compares depth and z, prints
`depth_steps <n> seeds <m>` and exits with an error when `n` is not 0. The 2D
counts and fingerprints of a run without it do not change. CMake detects the API
by looking for `yoga/YGNodeDepth.h`.

### The ratchets

`FlexPass` and `GridPass` compare five counts and a fingerprint with their
baseline file: `nacar/oracle/flex-baseline.txt` and
`nacar/oracle/grid-baseline.txt`. The counts are mismatch steps, mismatch seeds,
non-finite steps, non-finite seeds, and the fingerprint over every compared bit.
The seed count and the steps come from the baseline, so the counts only mean
something at the recorded values.

Any difference fails the test, higher or lower. The message names the count,
its baseline value and the measured value, and it states that a fix must lower
the baseline in the same commit. The failure also prints the first failing seed
with a shrunk reproduction.

A fix that lowers a count updates its baseline in the same commit. Recount with
the runner (add `--grid` for the grid baseline), then copy the counts into the
file:

```sh
build/oracle/nacar/oracle/nacar_oracle_run --seeds 10000 --no-isolate
```

A higher count is a regression. Do not raise a baseline to make the gate pass.

The flex and grid baselines record the counts at `1959db36`, after the
draw-order fix in `nacar/oracle/src/Properties.cpp` (commit `a3039e06`) and the
dirty-flag fix under `display: none` (commit `5d9aa7db`). Flex is 14281
mismatch steps in 3513 seeds, fingerprint `4c0e58ca4ec2560b`; grid is 14887 in
3729, fingerprint `17ded34ad966fa7a`. Under GCC and Clang, in Debug and Release,
the fingerprints are the same. The mismatch counts are not zero: both passes
still have history-dependent mismatches, and the baselines hold them until a
fix lowers them.

For a longer soak, use the runner, which is not part of the gate:

```sh
build/oracle/nacar/oracle/nacar_oracle_run --seeds 100000 --clusters 20
```

### CMake notes

Every test carries the `oracle` label and a 600 s timeout through
`gtest_discover_tests(nacar_oracle_test PROPERTIES LABELS oracle TIMEOUT 600)`. The
top-level `cmake_minimum_required` is still 3.13. `enable_testing()` runs only
when `NACAR_ORACLE=ON`, so the default build is unchanged.

## Extended pass

`--pass extended` runs a second scenario family, `generateExtended`, whose text
form ends in ` x`. On top of the flex edits it adds:

- Per-node configs. The planner makes a pool of three configs with point scales
  0, 1, 1.25, 1.5, 2 and 3, and random errata subsets of the single flags
  at bits 0 to 22. A node's config can change (`setconfig`), and a config's scale
  or errata can change in place (`configscale`, `configerrata`). The fresh tree
  mirrors every config of the pool, including unused ones.
- Node types. `YGNodeSetNodeType` to Default or Text on any node, containers
  included (`nodetype`).
- Display. `display: none` and `display: contents` toggles (`display`).
- Clone sessions. A step may open one (`CloneStart`): `YGNodeClone` of the live
  root, children shared and copied on write before each write, as in
  `tests/YGPersistenceTest.cpp`. The session runs 1 to 3 steps on its own model
  and is then freed (`CloneEnd`). The original's layout and dirty flags are
  snapshotted when the session opens and compared at each session layout and
  after the free.

After every layout the oracle checks, and counts each class separately:

| Class                                      | Check                                                                                 |
| ------------------------------------------ | ------------------------------------------------------------------------------------- |
| `mismatch`                                 | Live against fresh, bit for bit, every field of every node under the root.            |
| `nonfinite`                                | A non-finite field on either tree.                                                    |
| `dirty`                                    | A node under the root still dirty after the layout.                                   |
| `grid`                                     | The public-position rule below.                                                       |
| `clone-mismatch`, `clone-nonfinite`, `clone-dirty`, `clone-grid` | The same four checks on the clone session's tree.                |
| `clone-original-layout`, `clone-original-dirty` | The original tree's layout or dirty flags change during a session.              |

The public-position rule (`src/Invariants.h`, `gridCheck`) checks each node
against its own config's point scale `s`. Let `P` be the node's public absolute
edge, the sum of its public relative positions (`YGNodeLayoutGetLeft` or `Top`)
from the root, and `A` its unrounded absolute edge. `A` comes from an unrounded
reference tree: a fresh tree of the same final state with every config at point
scale 0. The rule is, by the node's own kind:

- Scale 0: `P` equals the parent's `P` plus the unrounded relative position.
- Text, `s` not 0: `P` equals the parent's `P` plus the unrounded relative
  position floored to the grid of `s`.
- Any other node, `s` not 0: `P` equals `A` rounded to the grid of `s`, and the
  public right (bottom) edge `P` plus the public size equals the unrounded right
  (bottom) edge rounded to that grid.

Rounding is `floor(x * s + 0.5) / s`, half up as Yoga rounds. Tolerance is
1e-3 points. Failures are reported as written; the rule is not relaxed to hide
them. This is the semantics that rounding-final implements (commit `2e28bee5`,
branch `rounding`). That fix is not merged, so on `1959db36` the grid class
stays high, and it is a ratchet until the fix merges.

A node removed from the tree but not freed is neither compared nor required to
be clean. Yoga lays out only the root's subtree.

`HistoryOracle.ExtendedPass` is a ceiling, not an exact ratchet. Each class's
steps and seeds in `extended-baseline.txt` may only fall. A rise fails and names
the class; the failure prints the first seed of that class with a shrunk
reproduction. The fingerprint is recorded but not gated, since any fix changes
it.

Base `1959db36` (integrate with the grid rule above), 10000 seeds, 30 steps,
`--no-isolate`. These are the `extended-baseline.txt` values:

| Class                    | Steps  | Seeds |
| ------------------------ | ------ | ----- |
| `mismatch`               | 7256   | 2150  |
| `nonfinite`              | 14     | 5     |
| `dirty`                  | 0      | 0     |
| `grid`                   | 48916  | 6008  |
| `clone-mismatch`         | 909    | 579   |
| `clone-nonfinite`        | 3      | 2     |
| `clone-dirty`            | 0      | 0     |
| `clone-grid`             | 6181   | 2849  |
| `clone-original-layout`  | 0      | 0     |
| `clone-original-dirty`   | 0      | 0     |

No seed asserted, crashed, disagreed with the model or was nondeterministic.
Fingerprint `b5cfc598d6b6ec4d`.

- `dirty` is 0. After any layout no node in the tree is dirty, including the
  subtree of a `display: none` node: `1959db36` clears the flags there (commit
  `5d9aa7db`). The baseline is 0, so any dirty node fails the gate.
- `grid` was 35626 steps in 4392 seeds before the rule above. The rise to 48916
  comes from the rule change, not from a change in Yoga's output: the new check
  compares each node with its own scale and with the unrounded reference, and it
  also checks scale-0 and Text nodes. The baseline is raised to these counts. It
  falls only when rounding-final merges.

The `mismatch` class is history dependence of the same kind as the flex pass.
The first repro (`--clusters`, `mismatch height none`, seed 166) lays out a
root with a flex-basis child, then again with a height constraint: the live
child's height is 0 and the fresh one's is 26. On `1d467184` it reproduced in a
clean process; the cluster (142 seeds, first seed 166) is unchanged on
`1959db36`.

## Runner

```sh
build/oracle/nacar/oracle/nacar_oracle_run --seeds 10000 --clusters 20
```

| Flag                  | Meaning                                                                                                                                                |
| --------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `--seeds N`           | Seeds to run (default 1000).                                                                                                                           |
| `--first S`           | First seed (default 1).                                                                                                                                |
| `--steps K`           | Steps per seed (default 30).                                                                                                                           |
| `--grid`              | Grid pass instead of the flex pass.                                                                                                                    |
| `--pass extended`     | Extended pass (see below). Takes neither `--grid`, `--detail-seed`, `--trace-seed` nor `--against`.                                                    |
| `--no-isolate`        | Run seeds in this process. By default each seed runs in a forked child, so a sanitizer abort or signal is counted as a crash, not as a runner failure. |
| `--check-model`       | Compare the model with Yoga's getters after every step.                                                                                                |
| `--final-layout-only` | Lay out only after the last step. A control that removes intermediate Yoga state from the comparison.                                                  |
| `--twice`             | Run each seed twice. A fingerprint difference is counted as nondeterminism.                                                                            |
| `--clusters N`        | Print the top N failure clusters, with a shrunk reproduction for each. Use a large N for all clusters.                                                 |
| `--detail-seed S`     | Print every failing step of seed S with its values.                                                                                                    |
| `--trace-seed S`      | Print the bits of every compared field at every layout of seed S. Diff two builds' traces to find the first divergence.                                |
| `--repro-seed S`      | Print the first failure of seed S and its shrunk reproduction.                                                                                         |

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
see
[the findings](../docs/spikes/2026-12-17-oracle-findings.md#repros-that-do-not-reproduce-standalone).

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
- `src/Extended.*`: the extended pass's engine, planner glue, and printer.
  `src/Invariants.h`: the grid rule and the snapshot comparisons, shared by the
  engine and the printed reproductions.
- `src/Shrink.*`, `src/Repro.*`: the shrinker and the reproduction printer.
- `src/Cli.cpp`: the runner. `test/HistoryTest.cpp`: the GoogleTest suite.
  `fuzz/FuzzOracle.cpp`: the libFuzzer entry point.
