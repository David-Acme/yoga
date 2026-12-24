# History-independence oracle

The oracle checks one property of Yoga's layout: after any sequence of edits,
the layout of the live tree must bit-match a fresh tree built from the final
state. Each run is a seeded scenario of edits (style changes, insert, remove,
move, measure-function leaves, layout calls). At every layout the oracle
compares, for every alive node, the bit patterns of left, top, right, bottom,
width, height, padding, border and margin with `std::bit_cast<uint32_t>`.
Rounding to the pixel grid does not touch `right` and `bottom`, so they also
show differences in unrounded sizes that the rounded box hides.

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

| Macro                         | Detected from                                           | Effect when absent                                                                             |
| ----------------------------- | ------------------------------------------------------- | ---------------------------------------------------------------------------------------------- |
| `NACAR_ORACLE_HAS_GRID`       | `YGNodeStyleSetGridArea`                                | Grid properties are not generated. `--grid` and `GridPass` are unavailable (`GridPass` skips). |
| `NACAR_ORACLE_HAS_GRID_LANES` | `YGDisplayGridLanes`                                    | `--grid-lanes` exits 2 and `GridLanesPass` skips.                                              |
| `NACAR_ORACLE_HAS_ORDER`      | `YGNodeStyleSetOrder`                                   | `Order` is not generated.                                                                      |
| `NACAR_ORACLE_HAS_CSS_NORMAL` | `YGJustifyAuto`                                         | Defaults of `JustifyContent` and `AlignContent` are `FlexStart`, as in v3.2.2.                 |
| `NACAR_ORACLE_HAS_GAP_VALUE`  | `YGValue YGNodeStyleGetGap`                             | Gap is set but not read back, because the older getter returns a float.                        |
| `NACAR_ORACLE_HAS_EXTENDED`   | `YGNodeClone`, `YGNodeSetNodeType`, `YGConfigSetErrata` | `--pass extended` exits 2 and `ExtendedPass` skips.                                            |

The same oracle runs unchanged on the v3.2.2 tag. Copy `nacar/oracle` into a
checkout of that tag, add the same top-level lines (`option(NACAR_ORACLE ...)`
and `add_subdirectory(nacar/oracle)`), and configure it the same way.

## CI gate

CI builds the gate under GCC and under Clang, both in Debug, then selects the
oracle label:

```sh
cmake -S . -B build/oracle -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ \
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

Every test of the suite carries the `oracle` label and runs in the gate. List
them with:

```sh
ctest --test-dir build/oracle -N -L oracle
```

They are in [`test/HistoryTest.cpp`](test/HistoryTest.cpp). Most check the
oracle itself. `FlexPass`, `GridPass`, `GridLanesPass`, `ExtendedPass` and
`ExtendedHistoryErrataPass` check the layout engine. A test skips when the Yoga
being built lacks the API it needs.

`DepthPass` edits depth styles and lays out in 3D, on 1000 seeds of each pass,
and no depth or z of the live tree may differ from a fresh tree.
`nacar_oracle_run --depth` adds the same to a run of any pass: it prints
`depth_steps <n> seeds <m>` and exits with an error when `n` is not 0. A step
counts when a depth or z differs although every box of the tree is bit equal,
when one is not finite, or when one changes on the original of a clone session.
A depth is measured for the box as laid out, so a tree whose boxes differ is
already counted as a mismatch.

A `--depth` run also gives some measured nodes a 3D measure function: a model
that shrinks as a whole to the depth it is offered, width and height included.
Its mismatch counts and fingerprint are therefore those of other trees than a
run without the flag. `--depth-blind` is the control: the same calls, with a
function that ignores the depth offered. A run without either flag keeps its
counts and fingerprints. CMake detects the APIs by looking for
`yoga/YGNodeDepth.h`.

[`test/FiniteLayoutTest.cpp`](test/FiniteLayoutTest.cpp) lays out 4000 random
trees under each of the default errata, `Classic` and `None`, and every size of
them must be finite. It draws what often freezes every growing item of a line.

### The ratchets

`FlexPass`, `GridPass` and `GridLanesPass` compare five counts and a
fingerprint with their baseline file: `nacar/oracle/flex-baseline.txt`,
`nacar/oracle/grid-baseline.txt` and `nacar/oracle/grid-lanes-baseline.txt`.
The counts are mismatch steps, mismatch seeds, non-finite steps, non-finite
seeds, and the fingerprint over every compared bit. The seed count and the steps
come from the baseline, so the counts only mean something at the recorded values.

Any difference fails the test, higher or lower. The message names the count,
its baseline value and the measured value, and it states that a fix must lower
the baseline in the same commit. The failure also prints the first failing seed
with a shrunk reproduction.

A fix that lowers a count updates its baseline in the same commit. Recount with
the runner (add `--grid` for the grid baseline and `--grid-lanes` for the grid
lanes one), then copy the counts into the file:

```sh
build/oracle/nacar/oracle/nacar_oracle_run --seeds 10000 --no-isolate
```

A higher count is a regression. Do not raise a baseline to make the gate pass.

The overflow flags have counts of their own, outside the fingerprint, in every
pass. `overflow_steps` and `overflow_seeds` count layouts where a flag of
the live tree is not the new tree's, or changes on the original of a clone
session. `silent_steps` counts layouts where a container does not report the
overflow of an item, and must be 0. Why the other two are not 0 is in
[overflow](../docs/reference/had-overflow.md#where-a-live-tree-can-differ).

The three baselines hold the current counts and fingerprints, which are the
same under GCC and Clang, in Debug and Release. A count above zero is a
history-dependent mismatch, and the baselines hold them until a fix lowers them.
What each fix did to them is in [changes from upstream](../docs/changes-from-upstream.md).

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
  0, 1, 1.25, 1.5, 2 and 3, and random subsets of [the drawn errata](#errata-drawn).
  Each config also has the `WebFlexBasis` and `FixFlexBasisFitContent`
  experiments on or off. A node's config can change (`setconfig`), and a
  config's scale, or its errata and experiments, can change in place
  (`configscale`, `configerrata`). The fresh tree mirrors every config of the
  pool, including unused ones.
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

| Class                                                            | Check                                                                      |
| ---------------------------------------------------------------- | -------------------------------------------------------------------------- |
| `mismatch`                                                       | Live against fresh, bit for bit, every field of every node under the root. |
| `nonfinite`                                                      | A non-finite field on either tree.                                         |
| `dirty`                                                          | A node under the root still dirty after the layout.                        |
| `grid`                                                           | The public-position rule below.                                            |
| `clone-mismatch`, `clone-nonfinite`, `clone-dirty`, `clone-grid` | The same four checks on the clone session's tree.                          |
| `clone-original-layout`, `clone-original-dirty`                  | The original tree's layout or dirty flags change during a session.         |

The public-position rule (`src/Invariants.h`, `gridCheck`) states what Yoga's
default [rounding](../docs/reference/rounding.md) writes. It checks each node
that has a box, against its own config's point scale `s`. Let `P` be the node's
public absolute edge, the sum of its public relative positions
(`YGNodeLayoutGetLeft` or `Top`) from the root, and `A` its unrounded absolute
edge. `A` comes from an unrounded reference tree: a fresh tree of the same final
state with every config at point scale 0.

- Scale 0: `P` equals the parent's `P` plus the unrounded relative position, and
  the public size equals the unrounded one.
- Text, `s` not 0: `P` equals the parent's `P` plus the unrounded relative
  position floored to the grid of `s`. The public size equals the unrounded one
  if that is a whole number of pixels or the float
  nearest to one, else the right (bottom) edge rounded up
  minus the left (top) edge rounded down.
- Any other node, `s` not 0: `P` equals `A` rounded to the grid of `s`, and the
  public right (bottom) edge `P` plus the public size equals the unrounded right
  (bottom) edge rounded to that grid.

A node inside `display: none`, or with `display: contents` below the root, has
no box. A root with the erratum `PixelGridRoundingFeedsLayout` asks for the
earlier rounding. Neither is checked.

Rounding, flooring and ceiling treat a value as whole or half with Yoga's own
`inexactEquals`, so the two share one tolerance. A public value may differ from
the expected one by 1e-3 points. `test/GridRuleTest.cpp` pins the rule.

A node removed from the tree but not freed is neither compared nor required to
be clean. Yoga lays out only the root's subtree.

`HistoryOracle.ExtendedPass` is a ceiling, not an exact ratchet. Each class's
steps and seeds in `extended-baseline.txt` may only fall. A rise fails and names
the class; the failure prints the first seed of that class with a shrunk
reproduction. The fingerprint is recorded but not gated, since any fix changes
it.

The counts are for 10000 seeds of 30 steps with `--no-isolate`. No seed asserts,
crashes, disagrees with the model or is nondeterministic.

- `dirty` is 0. After any layout no node in the tree is dirty, including the
  subtree of a `display: none` node: `1959db36` clears the flags there (commit
  `5d9aa7db`). The baseline is 0, so any dirty node fails the gate.
- `grid` was 35626 steps in 4392 seeds before the rule above. The rise to 48916
  comes from the rule change, not from a change in Yoga's output: the new check
  compares each node with its own scale and with the unrounded reference, and it
  also checks scale-0 and Text nodes. Fixes have lowered the count since.

The `mismatch` class is history dependence of the same kind as the flex pass.
No drawn erratum keeps a result between layouts on purpose, so each one is a
defect.

### Errata drawn

A config's errata are a random subset of every flag that `YGErrataToString`
names, so a flag added to the enum is drawn without an edit here. The
extended pass leaves out the errata that keep, on purpose, a layout that depends
on earlier ones: `HISTORY_ERRATA` in [`src/Model.h`](src/Model.h). A new erratum
of that kind must be added there, or the extended pass fails on it.

`ExtendedHistoryErrataPass` runs the seeds of the extended pass again, with
every erratum drawn. A live tree may then differ from a fresh one, so it prints
the `mismatch`, `grid`, `clone-mismatch` and `clone-grid` steps and seeds, and
[`overflow_steps`](#the-ratchets), and does not compare them. Every other class
must be empty, and so must `silent_steps` and the rounding check; no seed may
throw. A crash ends the test without naming the seed: the
runner isolates each one.

```sh
build/oracle/nacar/oracle/nacar_oracle_run --pass extended --history-errata
```

## Grid lanes

Grid lanes are a share of the grid pass with seeds of their own
(`GridLanesPass`, `--grid-lanes`), so the plain grid trees do not change. A lanes
seed plans the steps of the grid seed with the same number, with these
differences:

- Every config enables the experimental feature `GridLanes`. Without it a grid
  lanes container is laid out as a plain grid.
- Every node draws a `display`: grid lanes half of the time, else grid, flex,
  none or contents. The root starts as grid lanes.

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
| `--grid-lanes`        | The [grid lanes](#grid-lanes) share of the grid pass.                                                                                                  |
| `--pass extended`     | Extended pass (see below). Takes neither `--grid`, `--detail-seed`, `--trace-seed` nor `--against`.                                                    |
| `--history-errata`    | With `--pass extended`, draw [every erratum](#errata-drawn).                                                                                           |
| `--no-isolate`        | Run seeds in this process. By default each seed runs in a forked child, so a sanitizer abort or signal is counted as a crash, not as a runner failure. |
| `--depth`             | Also edit depth styles and 3D measure functions, and lay out in 3D (see [Test suite](#test-suite)).                                                    |
| `--depth-blind`       | `--depth` with 3D measure functions that ignore the depth offered.                                                                                     |
| `--check-model`       | Compare the model with Yoga's getters after every step.                                                                                                |
| `--final-layout-only` | Lay out only after the last step. A control that removes intermediate Yoga state from the comparison.                                                  |
| `--twice`             | Run each seed twice. A fingerprint difference is counted as nondeterminism.                                                                            |
| `--clusters N`        | Print the top N failure clusters, with a shrunk reproduction for each. Use a large N for all clusters.                                                 |
| `--detail-seed S`     | Print every failing step of seed S with its values.                                                                                                    |
| `--trace-seed S`      | Print the bits of every compared field at every layout of seed S. Diff two builds' traces to find the first divergence.                                |
| `--repro-seed S`      | Print the first failure of seed S and its shrunk reproduction.                                                                                         |

`--repro-seed`, `--scenario` and the shrinker do not take `--depth`.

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
- **rounding**: after a layout, a public value is not the one that rounding the
  whole tree would write, or an embedder that reads boxes only where
  `hasNewLayout` leads it (`src/EmbedderCopy.h`) misses one that changed. The
  flags are not judged on a tree with the legacy rounding pass. Any such step
  fails the gate.

## Scenarios and the shrinker

A scenario has a scale index (1, 1.5, 2, 2.625 or 3), its pass (flex, grid,
grid lanes, or extended with or without every erratum), a root entropy, a list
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
A setting of the fresh tree that holds the default, or a value the live tree
cleared, is left out, there and in the runner: the fresh tree never sets it. It compiles against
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
