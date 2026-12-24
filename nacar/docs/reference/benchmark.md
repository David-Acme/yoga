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

`static-flat`, `static-nested` and `static-list` are the same trees with
`position: static` below the root, at 200 and 2000 nodes. The root is then the
containing block of every node and
[looks for absolute boxes](layout-algorithm.md#absolute-boxes-below-static-nodes)
in all of them. They run `full`, `leaf-size`, `no-change` and `clone-leaf`.

`lanes-flat` and `lanes-text` are a grid lanes container of four columns whose
items have no position: fixed boxes, or measured leaves of which one in four
spans two tracks. They run `full` and `root-resize`, at 3 and 200 nodes: a pair
of items and a gallery.

That is 136 scenarios, and `percent 200 owner-noise` makes 137.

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

## Against upstream

`against_upstream.py` compares the fork with the Yoga it started from and writes
one report:

```sh
python3 nacar/bench/against_upstream.py --out build/upstream \
  --linker <path to ld.lld>
```

It builds both commits with the same compiler and flags, those of the library's
Release build, and links the harness sources of `nacar/bench/` against each. It
needs git, g++, ar, size and valgrind, and lld for cycles; no package. Upstream
`b38f9324` is in the history of this repository, and is fetched from GitHub if a
shallow clone lacks it. `--head` and `--upstream` take any revision.

| Section     | What it measures                                                                                                                              | Quiet machine |
| ----------- | --------------------------------------------------------------------------------------------------------------------------------------------- | :-----------: |
| `speed`     | Instructions of every scenario and of the screen rows, under cachegrind                                                                       |      no       |
| `cycles`    | Cycles of the screen rows in user mode, and the milliseconds they take at `--clock-ghz` (2 by default)                                        |      yes      |
| `visits`    | Nodes laid out or measured in nested trees of depth 4 to 48 ([`Visits.cpp`](../../bench/Visits.cpp))                                          |      no       |
| `memory`    | Type sizes, and heap bytes and allocations per node after a first layout                                                                      |      no       |
| `size`      | Bytes of code of the linked library, as [`check_size.py`](../../bench/check_size.py) counts them, with g++ and with `clang++` if it is there  |      no       |
| `chrome`    | Random trees that match Chrome 159 within 0.1, in six sets ([`ChromeTrees.cpp`](../../bench/ChromeTrees.cpp))                                 |      no       |
| `histories` | Random flex and grid histories that end unlike a new tree, or with a result that is not finite ([`Histories.cpp`](../../bench/Histories.cpp)) |      no       |

`--sections` runs some of them. Each keeps its figures in `<out>/<section>.json`,
and `<out>/report.md` is written from all of them, so the sections can run one at
a time. A section that did not run says so, and figures of other commits are left
out.

A **screen row** is a tree of 600 nodes (the median mobile page has 594 elements,
[Web Almanac 2024](https://almanac.httparchive.org/en/2024/markup)) of each shape,
and each of: first layout, one leaf's size, one leaf's style, the root's size, and
a leaf changed in a clone. The overall figure is the geometric mean of the ratios
of the rows that can be compared. A row is listed apart and left out of the mean
if one engine cannot run it, or if the two give a different layout. **What got
worse** lists every figure where the fork loses, in the means or not.

**Visits** count the nodes laid out or measured, in eight shapes of nested trees:
for the new tree, after its deepest text changes, and at a new width. They do not
depend on the machine. An engine leaves a shape after its first depth past 60,000
visits, since some shapes grow without end. A cell where the two engines give
another layout is marked and not counted as comparable.

The **Chrome** trees come in six sets, 62,000 trees in all. Their sizes are in
points unless the set says otherwise.

| Set         |  Trees | What it holds                                                                                      |
| ----------- | -----: | -------------------------------------------------------------------------------------------------- |
| `flex`      |  8,000 | Sizes, flex factors and alignment; percentage widths and flex bases; minimum sizes of 0            |
| `percent`   |  6,000 | The same with percentage paddings and margins, and automatic minimum sizes                         |
| `baseline`  |  8,000 | Items aligned to the baseline in rows, wrapping lines, columns and grids                           |
| `features`  | 16,000 | One feature in each group of 1,000 trees, such as wrapping lines, gaps, margins or an aspect ratio |
| `content`   | 16,000 | The same features under a root that is as wide as its content                                      |
| `alignment` |  8,000 | `start` and `end` in flex containers of every flow and writing direction, with absolute children   |

The report also splits `features` and `content` by feature.

Chrome's answers are kept in [`chrome/`](../../bench/chrome), so a run needs no
browser. [`chrome_answers.py`](../../bench/chrome_answers.py) writes them again
with a headless Chrome.

### Cycles

Cycles change with where the linker puts each function
([Mytkowicz and others](https://doi.org/10.1145/1508244.1508275)), so each engine
is linked in `--links` function orders (12) and measured `--rounds` times (3), as
[`run_scenarios.py cycles`](#cycles-on-hardware) does. The two engines take turns
in a random order within each row, and the rows are shuffled each round
([random interleaving](https://github.com/google/benchmark/blob/main/docs/random_interleaving.md)
lowers the spread). Every run is pinned to the CPU whose core was least busy, with
address space randomisation off where `setarch` may turn it off. The
[LLVM advice](https://llvm.org/docs/Benchmarking.html) to fix the frequency, to
reserve cores and to turn off the sibling thread needs root, and the script
changes none of that.

Each row's figure is upstream's cycles over the fork's, with the 95 % interval of
[Kalibera and Jones](https://kar.kent.ac.uk/33611/45/p63-kaliber.pdf) (equation 5)
over one median for each function order. A row whose interval is wider than 2 %
of the ratio is **too noisy**: it says how many function orders would give 1 %,
and the interval narrows with the square root of that number. Run the section on
a quiet machine, or with more `--links`. A busy machine also takes more cycles
for the same instructions, so quote milliseconds only from a quiet one.

A noisy row stays in the overall mean. Short rows are the noisiest, so leaving
them out would report the long ones alone. The interval of the overall figure
takes one geometric mean of all rows for each function order.

## Against Taffy

[`taffy/compare.py`](../../bench/taffy/compare.py) compares the fork with
[Taffy](https://github.com/DioxusLabs/taffy) 0.17.0, a layout library in Rust. Both
read the same trees, and one report is written for each section:

```sh
python3 nacar/bench/taffy/compare.py <section> --out build/taffy
```

| Section    | What it measures                                                                              | Also needs                                         |
| ---------- | --------------------------------------------------------------------------------------------- | -------------------------------------------------- |
| `accuracy` | Trees that match Chrome within 0.1, in the five sets of [Against upstream](#against-upstream) |                                                    |
| `fixtures` | The same for the fixtures of Taffy                                                            | `--taffy-source <checkout of Taffy>`               |
| `gentest`  | The same for the fixtures of Yoga                                                             | `--chrome <headless Chrome>`, Node and Playwright  |
| `speed`    | Instructions, cycles and allocations of five operations on 25 trees, and heap bytes per node  | `--taffy-source`, and `perf` counters in user mode |
| `size`     | Bytes of each library behind its C interface, native and, with `--wasi-sdk`, in WebAssembly   | brotli, binutils                                   |

It needs git, g++, ar and cargo. `--head` takes any revision of this repository.
`--also NAME=REV` adds another to `speed` and `size`, and
`--set NAME=TREES,ANSWERS` adds a set of trees to `accuracy`.

How to read the figures:

- **Two columns are ours.** "Errata 0" has every correction on. "Default" is what
  `YGConfigNew()` gives, so it is what a new user gets.
- **Two columns are Taffy's.** `TaffyTree` is its ready-made tree, and "low level" is
  its algorithms over a tree of our own. A ratio is ours over the better of the two,
  and only counts when the boxes are equal.
- **Some trees say more than one engine can.** Each report has a second table with only
  the trees that both express.
- **Trust instructions, not cycles**, unless the machine is quiet. Each count is that of
  one operation, and a tree gets 40 seconds of processor time before it is "no end".
- **Rounding to pixels is on**, as both libraries ship it. Taffy rounds the whole tree
  after every layout and we round what changed, so most of our lead after a change
  comes from there. The [study](../spikes/2026-12-23-against-taffy.md#is-it-fair) has
  the figures without it.
- **The compilers differ.** Ours is built with `-O2`, as the library is shipped, and
  Taffy with `opt-level = 3` and link-time optimisation, its best build.
- **The native size favours us.** A Rust library carries its standard library and ours
  uses the C++ library of the system. WebAssembly has no such difference.

### Web-platform-tests

[`wpt_trees.js`](../../bench/taffy/wpt_trees.js) takes the flex and grid containers out
of a checkout of [web-platform-tests](https://github.com/web-platform-tests/wpt), with
Chrome's boxes. [`wpt.py`](../../bench/taffy/wpt.py) lays them out with both engines and
judges them:

```sh
CHROME=<headless Chrome> node nacar/bench/taffy/wpt_trees.js <wpt> build/wpt \
  css/css-flexbox css/css-grid css/css-sizing css/css-align
python3 nacar/bench/taffy/wpt.py build/wpt \
  "yoga@0=build/taffy/yoga-trees boxes 0" \
  "yoga@default=build/taffy/yoga-trees boxes -1" \
  "taffy=build/taffy/taffy-target/release/taffy-compare boxes" \
  "taffy-own=build/taffy/taffy-target/release/taffy-compare boxes --own-algorithm"
```

The two programs are built by any run of `compare.py accuracy`. A container is kept
only when Chrome, drawing it alone, gives the boxes it has in the page, so the count
is of containers and not of tests. An engine is judged on those it can express, and
the report says what each one lacks.

`TaffyTree` measures every box without children as a leaf, so an empty grid is 0 by 0.
`--own-algorithm` sends such a box to the algorithm of its `display`, as an engine
built on Taffy can. Quote both.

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
