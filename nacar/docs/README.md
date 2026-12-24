# Documentation of nacar's Yoga fork

Start with [NACAR.md](../../NACAR.md): goals, branches and rules.

| Question                                 | Read                                                             |
| ---------------------------------------- | ---------------------------------------------------------------- |
| What does a term mean?                   | [Glossary](CONTEXT.md)                                           |
| What differs from upstream?              | [Changes from upstream](changes-from-upstream.md)                |
| What changed for a user of the engine?   | [Changelog](../CHANGELOG.md)                                     |
| What went wrong before?                  | [Lessons](lessons.md)                                            |
| What is left to do?                      | [Work ahead](plans/2026-12-21-roadmap.md)                        |
| How will 3D content take part in layout? | [Depth axis](plans/2026-12-21-depth-axis.md)                     |
| How will the layout core change?         | [Layout core refactor](plans/2026-12-21-layout-core-refactor.md) |

## Why: decisions

| Question                   | Read                         |
| -------------------------- | ---------------------------- |
| Which decisions are taken? | [Index](decisions/README.md) |

## What is true today: reference

| Question                                      | Read                                                        |
| --------------------------------------------- | ----------------------------------------------------------- |
| How does a layout run?                        | [Layout algorithm](reference/layout-algorithm.md)           |
| When is a result reused?                      | [Measurement cache](reference/measurement-cache.md)         |
| Which calls may share a tree between threads? | [Trees that share nodes, and threads](reference/threads.md) |
| How are sizes rounded?                        | [Pixel rounding](reference/rounding.md)                     |
| Which edges does a layout report?             | [Layout edges](reference/layout-edges.md)                   |
| How do auto margins take free space?          | [Auto margins](reference/auto-margins.md)                   |
| Where does a grid put an absolute child?      | [Grid containers](reference/grid.md)                        |
| Which style values are precomputed?           | [Style](reference/style.md)                                 |
| What does a value set to `YGUndefined` do?    | [Style](reference/style.md#cleared-values)                  |
| What does a node store?                       | [Node storage](reference/node-storage.md)                   |
| How does depth lay out?                       | [Depth](reference/depth.md)                                 |
| How does `aspect-ratio` behave?               | [Aspect ratio](reference/aspect-ratio.md)                   |
| What basis does `flex` give?                  | [The `flex` shorthand](reference/flex-shorthand.md)         |
| Which errata bits exist?                      | [Errata registry](reference/errata.md)                      |
| How do I build, and with which flags?         | [Build](reference/build.md)                                 |
| What does CI check?                           | [Continuous integration](reference/ci.md)                   |
| How do I run the oracle?                      | [Oracle](../oracle/README.md)                               |
| How do I run the determinism check?           | [Determinism](../determinism/README.md)                     |
| How do I run the benchmark?                   | [Benchmark and footprint](reference/benchmark.md)           |
| How do I compare with a browser?              | [Browser parity](../browser-parity/README.md)               |
| How does `max-content` size a box?            | [`max-content` sizes](reference/max-content.md)             |
| Where does a flex basis come from?            | [Percentage flex bases](reference/percentage-flex-basis.md) |
| How do grid lanes items align?                | [Grid lanes](reference/grid-lanes.md)                       |
| When is overflow reported?                    | [Overflow](reference/had-overflow.md)                       |
| What happens to a bad index?                  | [Index checks](reference/index-checks.md)                   |

## How to: guides

| Task                                 | Read                                                                   |
| ------------------------------------ | ---------------------------------------------------------------------- |
| Fix a bug that changes fresh layouts | [Add an errata bit](guides/add-an-errata-bit.md)                       |
| The oracle reports a seed            | [Investigate a failing seed](guides/investigate-a-failing-seed.md)     |
| Show what a change costs             | [Measure a performance change](guides/measure-a-performance-change.md) |
| Take upstream's changes              | [Merge upstream](guides/merge-upstream.md)                             |
| Give a tree a third axis             | [Lay out depth](guides/lay-out-depth.md)                               |

## Past: studies

| Question                     | Read                                 |
| ---------------------------- | ------------------------------------ |
| What was studied, and when?  | [Index of studies](spikes/README.md) |
| What was tried and rejected? | [Experiments](spikes/experiments.md) |

## Keeping these pages right

Follow [decision 0009](decisions/0009-documentation-standard.md), and run:

```sh
python3 -m unittest discover -s nacar/docs
python3 nacar/docs/check_docs.py
```
