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

## What the study found

The [study of the visits](../spikes/2026-12-21-fewer-visits.md) explains them.
A container is asked the same question under different keys: each ancestor's
height reaches it as a new height limit, and "exactly the size you just
reported" counts as a new question. One container was measured seven times at
the same width and gave the same size every time. The number of cache entries is
not the cause. Leaves already reuse an earlier result that answers the question.
Containers need equal keys.

Two prototypes were measured twice, by the study and by an independent build.
Cycles against `edf72b66`, medians of interleaved runs, 10,000 nodes:

| Layout                   | A: containers reuse an answer | A and B: lay a stretched child out once |
| ------------------------ | ----------------------------: | --------------------------------------: |
| nested, first layout     |                        -55.8% |                                  -56.5% |
| text, first layout       |                        -52.5% |                                  -53.3% |
| flat, first layout       |                         -0.3% |                                  -15.3% |
| nested, one leaf resized |                        -77.9% |                                  -77.4% |
| text, one leaf resized   |                        -87.5% |                                  -87.9% |
| nested, root resized     |                        -90.3% |                                  -90.5% |
| text, root resized       |                        -70.2% |                                  -70.4% |
| flat, root resized       |                         +4.0% |                                  -16.3% |

Trees of 200 nodes gain less: about 2% to 34%. The prototypes are not safe to
merge. They ignore results that depend on a definite height, except through a
slow scratch check.

This changes the order below. Fewer visits come first, because the gain is the
largest and the change is small. Resolved flex items, which this plan first put
at the top, become a later step that has to show its gain on what remains.

## Steps

Each step is its own branch and its own set of decisions. A step that does not
reach a clear gain for its size is dropped, and its measurements are kept in
`spikes/`.

1. **Fewer visits.** Reuse a container's measurement when it already answers the
   question, with exact keys and a recorded bit that says whether the result
   depends on the height. Then lay a stretched child out once when its cross size
   is known.
2. **Round only what changed.** After step 1, rounding the whole tree is 80% to
   87% of a relayout after one leaf changes. Skip a clean subtree that did not
   move.
3. **Resolved flex items.** Resolve each child once into a compact `FlexItem`
   that lives in the pass's own storage, and split `calculateLayoutImpl`, about
   900 lines, into one function per phase of the CSS algorithm. It is measured
   again after steps 1 and 2. It also gives one place that resolves margins in
   the item's own direction, which upstream gets wrong when logical and physical
   margins are mixed.
4. **Skip clean children** of a dirty container. Only a no-wrap column first, and
   only if that prototype gains at least 20%.
5. **Smaller nodes.** With fewer distinct questions, fewer cache entries may be
   enough. Measure four entries again after step 1.
6. **Depth and transforms.** Add an optional depth extent and alignment, and
   helpers for projected bounds, for 3D user interfaces. A tree that does not
   use them pays nothing.

Not planned now, with what would reopen them:

- **Fixed-point lengths.** An exact cache does not need them, and they change
  every result. Reopen if a comparison with Chromium after step 1 still shows
  many mismatches below 1/64 pixel. The unit would have to be 1/64 of a device
  pixel, or edges drift at scales such as 1.25 and 2.625.
- **Parallel layout.** Published results range from 3.2 times faster to slower,
  and the measure callback would need a stricter contract. Reopen if a large
  first layout is still too slow after step 3.

The open correctness branches keep merging meanwhile.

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
- A step that only saves work keeps every result bit for bit: the determinism
  hashes in both modes, and no oracle seed that passed may fail.
- Cycles, cache misses and branch misses before and after, with
  `nacar-bench-counters`, together with the instruction counts.
- The captures of real screens in `benchmark/captures`, not only our synthetic
  trees.
- Code size, stack depth per tree level and `sizeof(Node)`.
- A decision record, the reference pages and the changelog, in the same branch.
