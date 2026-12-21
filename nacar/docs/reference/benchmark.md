# Benchmark and footprint

The tools are in `nacar/bench/`. Build them with
[`NACAR_BENCH=ON`](build.md#fork-options). The gate they serve is
[decision 0006](../decisions/0006-instruction-counts-as-the-performance-gate.md).

## Scenarios

`nacar-bench <shape> <nodes> <operation>` runs one scenario in one process.
Instructions are counted only around the layout, not the tree build.

| Part      | Values                                                              |
| --------- | ------------------------------------------------------------------- |
| Shape     | `flat`, `nested` (fan-out 8), `text` (nested, with measured leaves) |
| Nodes     | 200, 2000, 10000                                                    |
| Operation | `full`, `leaf-size`, `leaf-style`, `no-change`, `root-resize`       |

That is 45 scenarios. `run_scenarios.py` runs them under cachegrind:

```sh
python3 nacar/bench/run_scenarios.py scenarios \
  --bench build/check/nacar/bench/nacar-bench --repeat 2 --out build/cg/head
```

Each row has the instructions, the allocations and their bytes, the measure
calls, and whether the repeats were identical. The command fails if they were
not.

`compare` reads two output directories:

```sh
python3 nacar/bench/run_scenarios.py compare \
  --base build/cg/base --head build/cg/head --margin-percent 0.1
```

A row fails if head instructions are above base by more than the margin, or if
an allocation count rises.

## Upstream captures

`run_scenarios.py captures` runs the upstream benchmark captures under callgrind,
counting `YGNodeCalculateLayout` only. See `--help`, and
[`benchmark/`](../../../benchmark) for the captures.

## Footprint

`nacar-footprint` prints the type sizes, the heap of a built tree, and the
allocations and transient peak of one layout.

## Allocation tests

`tests/YGAllocationTest.cpp` asserts exact allocation counts per operation. Its
`DISABLED_` tests are targets that are not met yet.
`tests/YGLifecycleLeakTest.cpp` checks that nothing leaks.

## What the counts do not show

Instructions and allocations say nothing about cache misses, cycles or binary
size. See [measure a performance change](../guides/measure-a-performance-change.md).
