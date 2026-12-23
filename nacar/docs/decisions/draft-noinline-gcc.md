# A hot function may be kept out of line with GCC alone

Status: Proposed. It adds one case to
[decision 0038](0038-inline-shape.md), which stays in force.

## Context

The fix for a line whose growing items all freeze adds one cold function to
`CalculateLayout.cpp`. With it GCC copies `sizeFlexLine` into
`calculateLayoutImpl`, which then has no room left for `resolveFlexibleLength`
and `measureNodeWithoutChildren`: 33 of 103 bench rows rose, by up to 2.3%, in
trees that never run the new code. With the body of the new function stubbed out
the rows did not move, so its size in the unit is the cause.

`sizeFlexLine` runs for every flex line, so it is neither cold nor recursive,
and decision 0038 marks only such functions `noinline`.

## Decision

A hot function that GCC keeps out of line, that loses that choice when the unit
changes, and that Clang inlines at a gain, is marked `YOGA_NOINLINE_GCC`.
`sizeFlexLine` is the one case.

## Consequences

- With GCC 16.2 no row rises above 0.1% and 24 fall, against the tree without
  the fix.
- Clang builds the same binary as without the attribute: no row rises and 29
  fall.
- The instantiation of `sizeFlexLine` for the min-content walk is kept out of
  line too.
- GCC 13.3, which CI has, was not measured.

## Options considered

| Option                                        | Why not                                                                   |
| --------------------------------------------- | ------------------------------------------------------------------------- |
| `YOGA_NOINLINE` on `sizeFlexLine`             | Clang inlines it: 41 rows rose with Clang, by up to 0.69%                 |
| `noinline` on the first pass                  | GCC still copies `sizeFlexLine`: every row measured kept its rise         |
| The test for the new case in the second pass  | GCC still copies `sizeFlexLine`: the cost is the new function, not its use |
| The new function in another file              | It calls three functions of this file, one of which recurses into the engine |
| `flatten` on `calculateLayoutImpl`            | It would take in the whole algorithm (decision 0038, option f1)           |

Reopen it if a GCC release inlines `sizeFlexLine` at a gain.

## Confirmation

The `bench` job of CI compares every scenario with the base of the change, at
0.1%.

## Sources

- GCC manual, [optimize
  options](https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html)
  (`large-function-growth`, `inline-unit-growth`).
