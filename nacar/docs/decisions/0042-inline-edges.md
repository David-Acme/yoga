# 0042. Layout edges and grid item limits state what is inlined

Status: Accepted, 2026-12-22 (auditor). It extends [0038](0038-inline-shape.md).

## Context

[0038](0038-inline-shape.md) left `calculateLayoutImpl` to GCC. With the work
on percentage limits merged, GCC stopped copying the margin reads of
`setLayoutEdges` into it, and 19 scenarios rose by up to 1.3 %.

A second cause showed while fixing it. `paddingAndBorderForAxis` is an inline
function in a header. The library holds one copy of it, the one of the unit
that the linker takes first, and each unit compiles its copy differently. A
change to `CalculateLayout.cpp` moved the copy that the grid ran, and `grid-text`
rows with it, although no grid code had changed.

## Options considered

GCC 16.2, 88 scenarios above 5,000 instructions, against the tree before,
2026-12-22. "Over" counts rows that rose by more than 0.1 %. "With the limits"
merges the work on percentage limits on top.

| Option                                                   | Over (max)   | With the limits | Mean   | Code   |
| -------------------------------------------------------- | ------------ | --------------- | ------ | ------ |
| Nothing                                                  | -            | 19 (+1.30 %)    | -      | -      |
| A: flatten `setLayoutEdges`                              | 12 (+0.18 %) | not measured    | -0.4 % | -0.3 % |
| B: A, and copy `paddingAndBorderForAxis` into callers    | 6 (+0.40 %)  | not measured    | -1.6 % | +2.2 % |
| C: flatten `calculateLayoutImpl`, stopped at large calls | 6 (+0.19 %)  | not measured    | -1.2 % | +5.3 % |
| D: B without A, and flatten the grid item limits         | 0            | 6 (+0.40 %)     | -1.4 % | +5.3 % |
| E: B, and flatten both overloads of the item limits      | 0            | 0               | -1.9 % | +4.9 % |
| F: B, and copy `computeMarginForAxis` into callers       | 0            | not measured    | -2.4 % | +4.8 % |
| G: A, flatten the padding helper and the item limits     | 0            | not measured    | -1.4 % | +2.8 % |
| H: B, and flatten the large overload of the item limits  | 0            | 0               | -1.9 % | +2.9 % |

A, B and C leave rows over. D does not keep the limits work flat. E and F cost
two points more code than H for little. G costs what H does and saves less.

## Decision

H: `setLayoutEdges` is flattened, `paddingAndBorderForAxis` is copied into its
callers, and the item constraints of a grid are flattened.

An inline function in a header that a hot path calls out of line is a reason to
state its inlining: its cost depends on a unit that the caller's author does
not see.

## Consequences

- Against the tree before, no scenario rises. Instructions fall by 1.9 % on
  average with GCC (0.5 % to 3.8 %) and by 0.9 % with Clang (up to 5.3 %).
  Layouts, hashes, type sizes and allocations are the same.
- The library's code grows from 501,858 to 516,248 bytes with GCC (+2.9 %) and
  from 415,825 to 416,277 with Clang (+0.1 %). The GCC figure is above the ceiling that
  [`check_size.py`](../../bench/check_size.py) had for GCC, so this change raises
  it. The bytes are the copies of the padding and border sums and of the grid
  item limits. Only GCC pays them: Android, iOS and macOS builds use Clang.
- Stack for each level of a tree grows with GCC from 1,472 to 1,504 bytes for
  flex and from 2,784 to 2,832 for grid. Clang stays the same. A GCC Debug
  build grows from 1,984 to 2,064 and from 3,376 to 3,440, because
  `always_inline` also applies without optimization.
- Cycles over 30 link orders, with two standard errors. GCC: `flat` 10,000 full
  -9.4 % ± 1.0 %, `grid-flat` 200 full -6.4 % ± 0.6 %, and six other scenarios
  between -1.5 % and -0.4 %. Clang: `grid-text` 200 full -6.9 % ± 0.8 %,
  `grid-flat` 200 full -5.1 % ± 0.8 %, and the flex scenarios show no
  difference.

## Confirmation

The `bench` job of CI compares every scenario with the base of the change, at
0.1 %.

## Sources

- GCC manual, [function
  attributes](https://gcc.gnu.org/onlinedocs/gcc/Common-Function-Attributes.html)
  (`flatten`, `always_inline`).
- GCC manual, [vague
  linkage](https://gcc.gnu.org/onlinedocs/gcc/Vague-Linkage.html), on the copies
  of inline functions.
