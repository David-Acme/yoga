# Measure a performance change

The tools are described in [benchmark](../reference/benchmark.md). The limit is
[decision 0006](../decisions/0006-instruction-counts-as-the-performance-gate.md).

## 1. Build base and head the same way

Make a worktree of the base commit. Build both with the same compiler, flags and
options:

```sh
cmake -S . -B build/bench -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DNACAR_BENCH=ON
cmake --build build/bench --target nacar-bench nacar-footprint
```

## 2. Run and compare

In each tree:

```sh
python3 nacar/bench/run_scenarios.py scenarios \
  --bench build/bench/nacar/bench/nacar-bench --repeat 2 --out build/cg
```

Then, with the two output directories:

```sh
python3 nacar/bench/run_scenarios.py compare \
  --base <base>/build/cg --head build/cg --margin-percent 0.1
```

No row may fail, unless the cycles of step 4 meet the exception of
[decision 0013](../decisions/0013-measure-cycles-over-several-links.md), or the
change fixes a wrong result and meets
[decision 0019](../decisions/0019-a-fix-may-cost.md). Check also that the layout hashes of the two runs are equal,
unless the change is meant to alter layouts.

## 3. Look for hidden costs

The gate counts instructions and allocations only.

- **Caches.** A change that inlines code can lower instructions and raise
  instruction cache misses. Run a cache simulation on both builds:

  ```sh
  valgrind --tool=cachegrind --cache-sim=yes --instr-at-start=no \
    --cachegrind-out-file=build/cs.out \
    build/bench/nacar/bench/nacar-bench nested 2000 full
  ```

  The studies estimate cycles as `Ir + 10 x (I1 misses + D1 misses) + 100 x
(LL misses)`.

- **Size.** Compare the text size of `nacar-bench` with `size`.
- **Memory.** Run `nacar-footprint`, and check `sizeof(Node)` (pinned by
  `tests/NodeSizeTest.cpp`).

## 4. Measure cycles

Cycles are the real goal. Use an idle Linux machine with lld, and the two build
directories of step 1:

```sh
python3 nacar/bench/run_scenarios.py cycles --base <base>/build/bench --self-check
python3 nacar/bench/run_scenarios.py cycles \
  --base <base>/build/bench --head build/bench
```

The first command must report no significant change. In the second, a change
counts only if the `Significant` column says so. Several rows with the same sign
are not extra evidence, as they share their programs. A change under about 1% is
not visible with the default run: raise `--links` (four times the orders halve
the interval). Never compare the cycles of two
binaries linked once each: where the linker puts the functions alone moves them
by up to 5% ([tool](../reference/benchmark.md#cycles-on-hardware)).

## 5. Report

State the base commit, compiler and flags, the sum and the worst row,
cycles with their two standard errors, allocations, sizes, and whether the determinism hash and oracle counts changed.

If you reject the change, add it to [experiments](../spikes/experiments.md), so
it is not tried again without a reason.
