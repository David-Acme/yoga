# Designs for edges on cached layouts

> **Dated study.** Date: 2026-12-21. Figures are those of that time.
>
> **Still valid:** why each rejected write rule was rejected.
>
> **Overtaken:** what the engine does now is in the
> [layout edges reference](../reference/layout-edges.md), and why in the
> [decision](../decisions/draft-cached-layout-edges.md).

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

Most of the cost on flat trees is inlining: with the fix, GCC stops inlining
`measureNodeWithoutChildren`. A trial that forced it inline cost 1.4% on
`flat-200-full` in place of 3.0%. The hint is not in the code.

## Verdict

Only restoring the edges after a measure pass keeps the output, the callbacks
and `hasNewLayout` as they were. A node with a baseline callback is the one
exception: it keeps the measured edges and empties its owners' cache.

## When to try again

If callbacks get their node's edges as arguments, measure passes can stop
writing to the layout. If cache keys become exact layout units, the cache key
designs become possible.
