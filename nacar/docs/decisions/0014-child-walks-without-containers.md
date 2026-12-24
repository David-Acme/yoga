# 0014. A child walk builds no container

Status: Accepted, 2026-12-22 (auditor).

## Context

[Decision 0007](0007-no-allocations-per-layout.md) asks for no allocation in a
layout. Two walks of a node's children broke it.

- MSVC's debug standard library allocates a proxy for every container object,
  even an empty one. The layout child iterator held a `std::forward_list` for
  `display: contents`, so each walk allocated. Eleven tests failed on MSVC Debug
  (x64 and arm64), and two tests of the depth axis failed later the same way.
- Children out of `order` were copied into a `std::vector` on every layout, on
  every compiler. 0007 lists this as not met.

## Decision

- The iterator keeps its own singly linked stack. It is one pointer and
  allocates only when a `display: contents` subtree is entered.
- `OrderedChildren` sorts up to 16 children in an inline array, and builds its
  vector only when it copies.
- Work that an ordinary layout does not need is in functions of its own, never
  inlined: the flattening and the sort in `OrderedChildren`, and the measurement
  of a root whose children have percentages of its width, with the walk that
  finds them.
- `justifyMainAxis`, which has one call site, carries no inlining attribute.
  Each compiler decides.

## Consequences

- A walk of ordinary children builds no container on any standard library.
- The stack's copy, move and destructor are the fork's own code to keep right.
- A level of recursion uses 128 to 288 more bytes of stack
  ([layout algorithm](../reference/layout-algorithm.md#stack)).
- Against `1626767e`, 18 of 45 rows of the
  [instruction gate](0006-instruction-counts-as-the-performance-gate.md) rose
  above 0.1% without `always_inline`, by at most 0.93% with GCC. This was
  accepted under [decision 0013](0013-measure-cycles-over-several-links.md):
  cycles decide when the two disagree. Nested trees ran about 2% fewer cycles,
  and no measured case ran more by over two standard errors. Cycles were
  measured for seven cases, not for each of the 18 rows.
- Against `7a01af0d` no row rises: GCC keeps the function out of line there too.
  The gain in cycles is not there any more: the same seven cases run 0.0% to 1.6%
  fewer, and only flat 10,000 full by more than two standard errors
  ([figures](../spikes/2026-12-21-debug-stl-allocations.md#merge-with-7a01af0d)).
- The `noinline` attributes are on cold paths. A compiler or source change can
  make them unnecessary.
- More than 16 children out of `order` still allocate.

## Options considered

The figures are in the
[study](../spikes/2026-12-21-debug-stl-allocations.md#iterator-designs).

- **Keep `std::forward_list`.** No instruction cost. Lost: it allocates on MSVC
  Debug. Reopen if that build no longer has to meet 0007.
- **An optional `std::forward_list`.** No code of our own. Lost: it fails the
  bench gate. Reopen if it passes on a later compiler.
- **Climb back through `getOwner()`.** No storage. Lost: a clone shares its
  children, whose owner is still the original, so the walk leaves the clone. It
  also fails the gate. Reopen if clones stop sharing children.
- **Sort into a vector.** The old code. Lost against 0007.
- **Pin only the walk** (`noinline` on `hasChildWithPercentageOfWidth`). The
  first form. Lost: after the merge with `5c672834`, the measurement that stayed
  inline in `calculateLayout` cost 2 instructions on every cached layout.
- **Keep the flattening and the sort in the constructor.** Less code. Lost: every
  container paid for the registers that the sort uses. Reopen if it passes the
  bench gate on a later compiler.
- **Mark those functions `gnu::cold` too.** Not needed for the gate, and it
  optimizes for size a sort that runs on every layout of a container with
  `order`. Reopen with a measurement that shows it faster.
- **`always_inline` on `justifyMainAxis`** (the form of `ed8d5461`). It passes
  the instruction gate. Lost: with GCC it enlarges the frame of
  `calculateLayoutImpl`, which recurses, and nested trees run more cycles. Reopen
  if a later compiler runs fewer cycles with it.
- **`noinline` on `justifyMainAxis`.** Lost: Clang inlines it by itself, and
  forcing it out of line costs cycles there. Reopen with a measurement on Clang
  that shows the opposite.
- **Keep the sorted list in the node.** Not measured. It grows every node. Reopen
  with a measurement that shows it faster.

## Confirmation

`tests/YGAllocationTest.cpp` (MSVC Debug in CI),
`tests/YGLayoutableChildrenCloneTest.cpp` for shared children,
`layoutable_children_iterator_copies_walk_independently`, and the
[bench gate](0006-instruction-counts-as-the-performance-gate.md). Cycles:
`run_scenarios.py cycles`. MSVC Debug passed on x64 and arm64 before the depth
axis was merged (the fork's CI, run 50917782246).

## Sources

- `7dd7ee63`, `9d415577`, `900620a3`, `d69bdd26`, `ec112ed7`; tests `f7c59183`, `b00f0ef4`.
- microsoft/STL, `stl/inc/xmemory`, `vector`, `forward_list`, `xstring`.
