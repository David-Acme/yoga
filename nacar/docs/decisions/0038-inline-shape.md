# 0038. Hot functions state what is inlined

Status: Accepted, 2026-12-22 (auditor).

## Context

GCC chooses what to inline for a whole translation unit, under limits on how far
the unit and each large function may grow. `CalculateLayout.cpp` reaches the
limit of the unit, so a change anywhere in it moved the choice elsewhere. New
code on a path that no scenario takes raised instruction counts by up to 4 %,
and each branch paid for that in the gate of
[decision 0006](0006-instruction-counts-as-the-performance-gate.md), or lost
time shaping correct code around the compiler. One example is the fix for
non-finite sizes of aspect ratios: three `text` rows rose by 0.11 % because GCC
stopped copying `boundAxisWithinMinAndMax` and `Style::resolvedMinDimension`
into `calculateLayoutImpl`, which the fix does not touch.

## Options considered

The figures compare each option with the same tree without it: GCC 16.2 and
Clang 23.1, 88 scenarios above 5,000 instructions, 2026-12-22. "Over" counts
rows that rose by more than 0.1 %.

| Option                             | GCC over (max) | GCC mean | GCC code | Clang over (max) | Clang code |
| ---------------------------------- | -------------- | -------- | -------- | ---------------- | ---------- |
| f1: flatten eight hot functions    | 6 (+0.96 %)    | -2.8 %   | +65 %    | 27 (+0.43 %)     | +3.6 %     |
| f3: f1, stopped at the cold walks  | 0              | -3.3 %   | +24 %    | 23 (+0.20 %)     | +3.6 %     |
| f4: f3 without the flex basis loop | 0              | -2.0 %   | +10 %    | 0                | +2.6 %     |

- **f1**, where nothing stops the flattening, takes the min-content walk and the
  content sizing into their callers. Lost on size. Without `noinline` on
  `calculateLayoutInternal`, which every variant has, a flattened function would
  take in the whole engine.
- **f3** is up to 3 % faster than f4 in cycles with GCC. Lost: more than twice
  the size, about 600 bytes more stack for each level of a flex tree, and rows
  over with Clang. It would be reopened by a user for whom speed is worth that
  size.
- **`always_inline` or `noinline` on single callees.** An attribute on a callee
  changes every site that calls it, and the choice that moves differs from site
  to site. No set of them passed: the four tried raised 22 to 88 rows, by up to
  10 %. The only harmless one, `noinline` on `justifyMainAxis`, is what GCC
  already does, and Clang's counts rose by up to 1.6 % with it.
- **GCC's limits** (`--param inline-unit-growth`,
  `large-function-growth`). Without the limits the engine runs 0.5 % fewer
  instructions, but the same changes still raised rows by up to 4 %. A build
  flag would also not reach the builds that compile the sources themselves, as
  React Native does.
- **A profile (PGO).** Not measured. It belongs to one compiler version and one
  set of workloads, and each user's build would have to apply it.
- **Nothing.** Three open changes moved 52 to 80 rows each, by up to 4.3 %.
  With f4 they moved 10, 33 and 0.

## Decision

The functions that run for every line, item or empty leaf are flattened, and the
recursive and cold functions that they call are kept out of line, with the two
attributes of [`Flatten.h`](../../../yoga/algorithm/Flatten.h). MSVC has
neither, so it builds as before.

When a row that a change does not touch moves:

1. Compare the functions of that row (`cg_annotate --diff` of the two
   scenario files).
2. Find which function lost its copy: it appears, or grows by what another
   loses, although neither was edited. `-fopt-info-inline-missed` says why GCC
   refused.
3. Flatten the caller. Mark a callee `noinline` only if it is cold or
   recursive. Then measure cycles: a forced choice can lower instructions and
   still be slower.

## Consequences

- On the tree the change was made on, no scenario rises. Instructions fall by
  1.9 % on average with GCC (up to 5.4 %) and 5.0 % with Clang (up to 12 %).
  Layouts, hashes, type sizes and allocations are the same.
- With GCC 13.3, which CI has, 79 of 103 rows fall, by 3.5 % on average and up
  to 8.1 %. Four rise, all `grid-flat`: 200 nodes `full` by 0.74 % and
  `root-resize` by 0.46 %, 2,000 nodes by 0.31 % and 0.19 %. These figures
  include decisions 0039 and 0040 and the grid fix merged with this one.
- The library's code grows from 447,951 to 493,862 bytes with GCC (+10.2 %) and
  from 399,605 to 410,011 with Clang (+2.6 %).
- Stack for each level of a tree, flex and grid: 1,600 and 2,912 to 1,472 and
  2,784 bytes with GCC, 1,520 and 2,816 to 1,552 and 2,848 with Clang.
- A new hot function that no flattened function calls needs `YOGA_FLATTEN`, and
  a new cold function that one calls needs `YOGA_NOINLINE`.
- A change still pays where its new code runs, and for a function it moves to
  another file, which no attribute on a caller reaches.
- `calculateLayoutImpl` is not flattened, so GCC still chooses what it inlines.
- A 200-node flat grid does not get faster in cycles with GCC: +0.6 % ± 0.4 %
  on the tree the options were measured on, although instructions fall.
  Branch misses, instruction cache misses, micro-operations and op cache misses
  show no difference beyond their noise, so no cause was found to remove.

## Confirmation

- The `bench` job of CI compares every scenario with the base of the change, at
  0.1 %. A lost attribute shows there as rows that rise.
- `ctest -R library_size` fails when the code is above the ceiling in
  [`check_size.py`](../../bench/check_size.py). It shows a flattened function
  that starts to take in a cold one.

## Sources

- GCC manual, [function
  attributes](https://gcc.gnu.org/onlinedocs/gcc/Common-Function-Attributes.html)
  (`flatten`, `noinline`) and [optimize
  options](https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html)
  (`inline-unit-growth`, `large-function-growth`).
- Clang, [attribute
  reference](https://clang.llvm.org/docs/AttributeReference.html#flatten).
