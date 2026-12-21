# Plan: layout core refactor

Status: Proposed, 2026-12-21. Base: `edf72b66` on `integrate`.

## Goal

Make the engine do much less work per layout, and make the cost of a relayout
follow the nodes that changed. Speed comes first. Every step must also leave the
code easier to read, keep the correctness goals in `NACAR.md`, and keep the old
behaviour available through errata.

## Where the time goes

Measured with hardware counters on a Zen 3 laptop CPU, GCC Release (`-O2`), user
mode, one pinned core, other builds frozen. Trees come from `nacar-bench`,
10,000 nodes.

| Layout                    |     Time | Cycles per node | Instructions per node | Instructions per cycle | L2 misses per node |
| ------------------------- | -------: | --------------: | --------------------: | ---------------------: | -----------------: |
| flat, first layout        |  2.68 ms |           1,064 |                 3,377 |                   3.18 |                5.8 |
| flat, one leaf resized    |  1.78 ms |             700 |                 2,568 |                   3.67 |                5.8 |
| nested, first layout      |  9.61 ms |           3,791 |                11,648 |                   3.07 |               21.7 |
| nested, one leaf restyled |  0.42 ms |             157 |                   502 |                   3.20 |                1.8 |
| text, first layout        | 18.80 ms |           7,445 |                23,436 |                   3.15 |               16.7 |
| text, root resized        | 16.62 ms |           6,673 |                21,711 |                   3.25 |               16.0 |

What this says:

- The engine is limited by the amount of work, not by memory. It runs more than
  three instructions per cycle. Rearranging node data for the cache is not the
  first lever. This corrects our earlier guess that the 688-byte node was the
  main cost.
- Instruction counts are a fair proxy for time here, so the 0.1% instruction
  gate stays useful. Time is still checked at each milestone.
- Each node of the text tree is visited 14.5 times in one layout: 26,011
  measures, 106,071 cached measures, 4,684 layouts and 8,747 cached layouts.
- Each phase of the flex algorithm asks every child again for its margins, its
  minimum and maximum sizes and its flex factors, through the style value pool.
- After one leaf of a flat container changes, all 9,998 siblings run through the
  flex loop again, although their inputs are the same.

## Steps

Each step is its own branch and its own set of decisions. A step that does not
reach a clear gain is dropped, and its measurements are kept in `spikes/`.

1. **Resolved flex items.** Resolve each child once into a compact `FlexItem`
   that lives in the pass's own storage, not in the node. Every phase reads that
   array. Split `calculateLayoutImpl`, about 900 lines, into one function per
   phase of the CSS algorithm that takes the container's constants and the
   items. Results stay identical bit for bit.
2. **Incremental relayout.** Skip a clean child whose inputs did not change, and
   round again only the nodes whose size or absolute position changed. Results
   stay identical bit for bit.
3. **Fewer visits.** Redesign the measurement cache so a node is measured once
   per question that is really different, and so a hit is exact by construction.
   The research report decides the design.
4. **Exact layout unit.** Evaluate fixed-point lengths of 1/64 pixel, as Chromium
   uses, for exact cache keys, equal results on every compiler and no NaN. This
   changes results, so it needs its own decision with figures.
5. **Smaller nodes.** Move rarely used fields and most cache entries out of the
   node. This helps memory first and speed second.
6. **Depth and transforms.** Add an optional depth extent and alignment, and
   helpers for projected bounds, for 3D user interfaces. A tree that does not
   use them pays nothing.

The open correctness branches merge first, because they edit the same functions.

## Targets

These are goals to test, not promises.

| Measure                                   |        Today |                        Target |
| ----------------------------------------- | -----------: | ----------------------------: |
| flat, first layout, instructions per node |        3,377 |                 1,700 or less |
| text, first layout, instructions per node |       23,436 |                 9,000 or less |
| visits per node, text, first layout       |         14.5 |                     5 or less |
| flat, one leaf resized                    |      1.78 ms |                0.1 ms or less |
| bytes per node                            |          688 |                   400 or less |
| against Taffy on the same trees           | not measured | equal or faster on every tree |

## How a step is accepted

- The gates every branch passes: tests on two compilers, sanitizers,
  determinism, the history oracle, instruction counts and mutants.
- Steps 1 and 2 also keep the determinism hash and every oracle fingerprint
  unchanged.
- Cycles, cache misses and branch misses before and after, with
  `nacar-bench-counters`, together with the instruction counts.
- The captures of real screens in `benchmark/captures`, not only our synthetic
  trees.
- Code size, stack depth per tree level and `sizeof(Node)`.
- A decision record, the reference pages and the changelog, in the same branch.
