# Benchmark and footprint

The tools are in `nacar/bench/`. Build them with
[`NACAR_BENCH=ON`](build.md#fork-options). The gate they serve is
[decision 0006](../decisions/0006-instruction-counts-as-the-performance-gate.md).

## Scenarios

`nacar-bench <shape> <nodes> <operation>` runs one scenario in one process.
Instructions are counted only around the layout, not the tree build.

| Part      | Values                                                                                                     |
| --------- | ---------------------------------------------------------------------------------------------------------- |
| Shape     | `flat`, `nested` (fan-out 8), `text` (nested, with measured leaves), `list` (rows of 7 leaves in a column) |
| Nodes     | 200, 2000, 10000                                                                                           |
| Operation | `full`, `leaf-size`, `leaf-style`, `no-change`, `root-resize`, `clone-leaf`; `list`: see below             |

`clone-leaf` changes a leaf's size on a new root and a new path down to it, with
every other node shared with the tree before. `list` runs `full`, `clone-leaf`,
`grow-whole` and `grow-fraction`: the last two make a leaf taller by 20 and by
20.5 points, so the rows below move by a whole number of pixels or not.

`grid-flat`, `grid-nested` and `grid-text` are the first three trees with grid
containers, at 200 and 2000 nodes: a flat grid has four columns, and a nested
one alternates between one and four.

`grid-dense` is `grid-flat` with `dense` packing and a 2 × 2 item in every five.
It runs only `full`, at 200 and 2000 nodes.

That is 104 scenarios, and `percent 200 owner-noise` makes 105.
`run_scenarios.py` runs them under cachegrind:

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

A base older than a scenario does not know it. Run that base with
`--allow-unknown`: it records the scenario as unknown, and `compare` lists it as
new, with nothing to compare. A scenario that has no record on one side, or that
the head does not know, is an error.

## Upstream captures

`run_scenarios.py captures` runs the upstream benchmark captures under callgrind,
counting `YGNodeCalculateLayout` only. See `--help`, and
[`benchmark/`](../../../benchmark) for the captures.

## Cycles on hardware

`nacar-bench-counters <shape> <nodes> <operation>` runs one scenario 10 times
(10000 nodes) or 40 times and prints the hardware counters of the repetition at
the lower quartile of cycles: `cycles`, `instructions`, `branch-misses` and
`l1d-misses`, user mode only. A counter that the CPU does not have prints as
`missing`. It is built on Linux only.

`run_scenarios.py cycles` compares two Release build directories:

```sh
python3 nacar/bench/run_scenarios.py cycles \
  --base <base>/build/bench --head build/bench --linker <path to ld.lld>
```

- It compiles [`Counters.cpp`](../../bench/Counters.cpp) of the current tree
  against each build's headers, so both sides are measured by the same program.
  Build the `yogacore` target of both directories first.
- It links that program against each side's library in `--links` function
  orders (default 8) with lld's `--shuffle-sections`. `--linker` defaults to
  `ld.lld`. Without lld it stops: it never measures one link only.
- It runs base and head in turn, `--rounds` times (default 4), on one CPU
  (`--cpu`, by default the last one allowed). Every run is a new copy of the
  program at one path, so neither side has a path or pages of memory of its own.
- For each scenario and counter it prints the mean of each side over the orders,
  the change, two standard errors of the change, and whether the change is
  significant: larger than two standard errors and than 0.05%.
- The default is seven scenarios (`--scenario "<shape> <nodes> <operation>"`
  picks others) and takes about a minute on an idle machine.
- `--self-check` compares the base with itself and fails on a significant
  change. Run it before trusting a machine.

**What a result can show.**

- The rows are not independent. They come from the same programs, run next to
  each other, so whatever favours one program moves every row. Seven rows with
  the same sign are not seven pieces of evidence.
- With the default 8 orders, two standard errors of cycles are usually 1% or
  more, so a change under about 1% does not show.
- A row of unchanged code can cross two standard errors by chance, above all the
  miss counts, which vary little between orders. With 28 rows, `--self-check`
  then fails on one of them. Run it again: chance does not pick the same row
  with the same sign each time.
- The interval shrinks with the square root of `--links`: 32 orders halve it
  and take four times as long. `--rounds` lowers only the run-to-run noise, not
  the effect of the function order.

Both builds need the same compiler and flags. It needs
`kernel.perf_event_paranoid` of 2 or less. It does not stop other processes: run
it on an idle machine. Why several links:
[decision 0013](../decisions/0013-measure-cycles-over-several-links.md).

## Inlining

GCC decides what to inline for a whole translation unit, under limits on how
far the unit and each large function may grow. `CalculateLayout.cpp` reaches
them, so code added anywhere in it, cold code too, can take a hot call out of
line and raise rows that the change does not touch. The hot functions therefore
state the choice, with the attributes of
[`Flatten.h`](../../../yoga/algorithm/Flatten.h)
(records [0038](../decisions/0038-inline-shape.md) and
[0042](../decisions/0042-inline-edges.md)):

- `YOGA_FLATTEN` inlines every call in the function's body and the calls inside
  those: `measureNodeWithoutChildren`, `measureNodeWithFixedSize`,
  `distributeFreeSpaceFirstPass` and `SecondPass`, `justifyMainAxis`,
  `sizeFlexLine`, `calculateFlexLine`, `setLayoutEdges` and the item
  constraints of a grid.
- `YOGA_ALWAYS_INLINE` copies a function into every caller:
  `paddingAndBorderForAxis`, `setLayoutEdges` and the rounding of a coordinate.
- `YOGA_NOINLINE` is where that stops: `calculateLayoutInternal`, the
  min-content walk and the content sizing.

A new function that runs for every item or line, and is not called from a
flattened function, gets `YOGA_FLATTEN`. A new cold or recursive function that
is called from a flattened one gets `YOGA_NOINLINE`, or its whole body is
copied into each such caller.

**When a row that the change does not touch moves**, compare the functions of
that row:

```sh
cg_annotate --diff build/cg/base/nested-2000-full.0.out \
  build/cg/head/nested-2000-full.0.out
```

A rise from inlining shows a function that appears or disappears, or grows by
about what another loses, although neither was changed. A rise from new work
shows in the functions that the change edits. For the first, look at which
calls GCC refused and why, with `-fopt-info-inline-missed` on the one file.
Then mark the caller, not the callee: an attribute on a callee changes every
site that calls it.

An inline function in a header is the exception. The library holds one copy of
it, from whichever unit the linker takes first, and each unit compiles its copy
differently, so a change to one file can change what the code of another runs.
`nm -CS` on the object files shows copies of different sizes. State the
inlining of such a function on the function itself.

`ctest -R library_size`, in a Release build with `NACAR_BENCH=ON` on Linux,
fails when the library's code is above the ceiling of its compiler in
[`check_size.py`](../../bench/check_size.py). A compiler without a ceiling
prints the size and passes. A large rise usually means that a flattened
function now takes in a cold one.

The check links the library first, because the archive counts an inline function
once for each object file that calls it and a program gets it once. In `5f9dc6d4`
the archive had 525,540 bytes of code with GCC 16 and the linked library
491,237. Moving the sorting of children to a source file took 28,644 bytes from
the archive and 1,059 from the linked library.

## Footprint

`nacar-footprint` prints the type sizes, the heap of a built tree, and the
allocations and transient peak of one layout.

## Allocation tests

`tests/YGAllocationTest.cpp` asserts exact allocation counts per operation. Its
`DISABLED_` tests are targets that are not met yet.
`tests/YGLifecycleLeakTest.cpp` checks that nothing leaks.

## What the counts do not show

Instructions and allocations say nothing about cache misses, cycles or binary
size. [Cycles on hardware](#cycles-on-hardware) measures the first two. See [measure a performance change](../guides/measure-a-performance-change.md).
