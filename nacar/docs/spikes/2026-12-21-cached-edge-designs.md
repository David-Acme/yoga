# Designs for edges on cached layouts

> **Dated study.** Date: 2026-12-21. Figures are those of that time.
>
> **Still valid:** why each rejected write rule was rejected.
>
> **Overtaken:** what the engine does now is in the
> [layout edges reference](../reference/layout-edges.md), and why in the
> [decision](../decisions/0020-edges-on-cached-layouts.md).

Question: which write rule keeps layout margins, borders and paddings equal to a
fresh tree's, with every bench row without percent or logical edges within 0.1%?

The design in use is in [the reference page](../reference/layout-edges.md).
The others are below.

## Command

`nacar_oracle_run --seeds 10000 --per-seed [--grid]`, with and without the web
flex basis, and `nacar/bench/run_scenarios.py`, then `compare
--margin-percent 0.1`. Instruction counts; 46 rows.

## Figures

| design                                             | base       | oracle                                           | bench                               | why not                                                                                                     |
| -------------------------------------------------- | ---------- | ------------------------------------------------ | ----------------------------------- | ----------------------------------------------------------------------------------------------------------- |
| Write on layout misses and measure-leaf cache hits | `6a022db7` | 19 material pass-to-broken seed and config pairs | `text-200-leaf-style` +1.90%        | a later cache hit keeps another owner's edges                                                               |
| Owner width in the layout cache key                | `6a022db7` | 10, 9, 14, 10 pass-to-broken seeds               | 35 rows fail, worst +7.8%           | cost                                                                                                        |
| Owner width stamped in `LayoutResults`             | `6a022db7` | legacy flex 14334 to 12322 steps                 | 24 rows fail, percent row +41.2%    | grows `LayoutResults` from 396 to 400 bytes                                                                 |
| Measure passes write no edges                      | `1959db36` |                                                  | 35 rows fail, `flat-200-full` +3.2% | callbacks read the previous layout's edges                                                                  |
| Measure passes empty the owners' layout cache      | `1959db36` |                                                  | `flat-200-full` +0.11%              | a cached row gets a new layout pass, which `measuring_clean_baseline_row_keeps_layout_of_its_items` forbids |

The figures of the first three rows were recorded while those designs were on
the branch and were not measured again. The oracle counts of the first two rows
are for legacy flex, legacy grid, web flex and web grid.

A measure callback probe, for "measure passes write no edges": a baseline row
is 53 high in the live tree and 55 in a fresh one.

The `Style` bit that says an edge depends on the owner costs 3 to 5 instructions
per node in loops that do not read it, if it is placed between the other
bitfields.

## The design in use

Against `27af0062`, GCC, 46 rows: all 46 fail the margin. Flat trees cost 3.0%
more instructions on full layouts and root resizes and 1.0% on leaf changes,
nested trees 0.3% to 2.0% and text trees 0.2% to 1.0%. A relayout with no change
costs 8 instructions more (783 to 791 flat, 838 to 846 nested and text), which
is above 0.1% for any design that tests a bit on a cache hit. Layout hashes,
allocations, bytes and measure calls are equal on every row.

One flex seed, 1234, goes from passing to failing, by 0.000003 on a bottom
margin. A layout made for a width of 89 is reused for 88.99999, inside the
cache's tolerance. The margin now matches that layout. Before, a measurement
overwrote it with the fresh value, which had not placed the box.

## Ways to lower the cost

Measured on 2026-12-22 against `27af0062`, GCC. The restored edges cost a flag
test for each cache hit and each measure pass.
The rest is what GCC does with the larger functions: it stops inlining
`measureNodeWithoutChildren`, and it saves more registers in
`calculateLayoutInternal`, whose code grows from 2,496 to 3,495 bytes. Four forms
that shrink one of the two were tried. Instructions per node:

| Form                                                                      | Flat, full | Flat, leaf size | Nested, full | Nested, leaf size | Text, full |
| ------------------------------------------------------------------------- | ---------: | --------------: | -----------: | ----------------: | ---------: |
| **As in the engine**                                                      |     +3.00% |          +0.95% |       +1.69% |            +1.06% |     +0.38% |
| `measureNodeWithoutChildren` forced inline                                |     +1.39% |          +0.99% |       +1.46% |            +1.21% |     +0.46% |
| Same, and the save and restore out of line, taking the visit as a closure |     +6.41% |          +5.13% |       +6.08% |            +4.87% |     +2.36% |
| Same, taking the visit's 13 arguments                                     |     +1.51% |          +1.82% |       +1.80% |            +1.69% |     +0.44% |
| Same, without the forced inline                                           |     +2.46% |          +1.82% |       +1.89% |            +1.57% |     +0.37% |
| A copy of `calculateLayoutInternal` for nodes with such edges             |     +2.66% |          +2.28% |       +1.93% |            +1.32% |     +0.19% |

In the last one the common function is as small as the base's, 2,465 bytes, and
it still counts more instructions. So these figures follow the compiler's choices
more than the work done. Cycles, 30 function orders, on a quiet machine:

| Form                                         | Flat, full    | Nested, full  | Flat, leaf size |
| -------------------------------------------- | ------------- | ------------- | --------------- |
| **As in the engine**                         | +3.1% +- 1.5% | +0.6% +- 1.5% | -0.1% +- 1.3%   |
| Out of line with arguments, no forced inline | +3.2% +- 1.4% | +1.2% +- 1.7% | +2.0% +- 1.6%   |

The other forms were only measured on a busy machine, where none was faster than
the form in the engine. It was kept.

## Verdict

Only restoring the edges after a measure pass keeps the output, the callbacks
and `hasNewLayout` as they were. A node with a baseline callback is the one
exception: it keeps the measured edges and empties its owners' cache.

## When to try again

If callbacks get their node's edges as arguments, measure passes can stop
writing to the layout. If cache keys become exact layout units, the cache key
designs become possible.
