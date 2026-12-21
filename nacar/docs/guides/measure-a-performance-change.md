# Measure a performance change

The tools are described in [benchmark](../reference/benchmark.md). The limit is
[decision 0006](../decisions/0006-instruction-counts-as-the-performance-gate.md).

## 1. Build base and head the same way

Make a worktree of the base commit. Build both with the same compiler, flags and
options:

```sh
cmake -S . -B build/bench -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_FLAGS=-ffp-contract=off -DCMAKE_CXX_FLAGS=-ffp-contract=off \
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

No row may fail. Check also that the layout hashes of the two runs are equal,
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

## 4. Report

State the base commit, compiler and flags, the sum and the worst row,
allocations, sizes, and whether the determinism hash and oracle counts changed.

If you reject the change, add it to [experiments](../spikes/experiments.md), so
it is not tried again without a reason.
