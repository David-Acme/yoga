# Round only what changed (2026-12-22)

Still holds: everything below. The decision that uses these figures is
[round only the subtrees that changed](../decisions/draft-round-only-changed-subtrees.md),
and the current rules are in [rounding](../reference/rounding.md#when-it-runs).

## Question

The pass visited every node on every layout. Which subtrees can it skip and
still write, bit for bit, what a pass over the whole tree writes?

## What a skip needs

1. Nothing in the subtree was written by layout since it was last rounded.
2. Its place gives the same rounding as then.

### What writes a layout

Only a performed layout of a node writes the positions of its children, so a
performed layout clears the node's stamp, and its owners are being laid out too.
Three cases break the second half of that sentence, and each clears the stamps
itself:

| Case                                   | Why the owners do not know                                                                                         |
| -------------------------------------- | ------------------------------------------------------------------------------------------------------------------ |
| Absolute child of a static box         | The containing block higher up positions it                                                                        |
| Baseline aligned grid item             | Track sizing lays it out in every run, also while the grid is only measured, and the grid may then keep its layout |
| Layout started on a node with an owner | The owner takes no part                                                                                            |

`YGNodeSwapChild` needs nothing of its own: it marks the parent dirty, unless the
new child is a clean clone of the replaced one, which holds the same values.

The second case was not found by reading the code. The history oracle found it,
in one of 3000 grid seeds at a scale of 1.

Flex lays out the children of a container for their baselines while the
container is only measured. That happens only when the container is dirty, so it
and every node above it are laid out later in the same pass.

### When the same part of a pixel means the same bits

The pass computes each node relative to the whole pixel of its parent's leading
edge: `x = parent part + unrounded left × scale`. The children of a node see
only its part of a pixel and, through it, its rounded edge, so the same part
gives the same inputs and the same bits, at any distance from the origin. Three
things do see more, and are never skipped:

- A `Text` node with children. Its public edge is its parent's edge plus the
  float of its own floored position.
- A node above a descendant with another scale, which counts from the origin.
- A part of a pixel that two floats do not hold exactly.

On the oracle's seeds the relative arithmetic gives the same bits as the pass
over absolute points that it replaced, except where that pass left a stale value.

## Designs compared

Instructions against the chosen design, GCC 16.2, `-O3`, from
`run_scenarios.py compare`, rows with 10000 nodes. The two other designs were
built as patches of the chosen one.

| Scenario                                              | Chosen: part of a pixel | Absolute origin | "Moved" flag |
| ----------------------------------------------------- | ----------------------: | --------------: | -----------: |
| `list grow-whole`                                     |               2,777,833 |         +38.1 % |      +38.6 % |
| `list clone-leaf`                                     |               3,571,956 |         +46.3 % |      +46.3 % |
| `nested clone-leaf`                                   |              15,884,876 |         +14.4 % |      +14.2 % |
| `nested leaf-size`                                    |              13,786,604 |         +16.3 % |      +16.4 % |
| `text leaf-size`                                      |              23,911,668 |          +9.1 % |       +9.2 % |
| `nested leaf-style`                                   |                 928,879 |           0.0 % |        0.0 % |
| Scenarios more than 0.1 % above the chosen one, of 66 |                         |              26 |           36 |
| `Node` bytes                                          |                     680 |             688 |          680 |

Both losers visit every subtree that moved, however far.

## Figures

GCC 16.2, `-O3`, instructions per layout, against `27af0062`, which has neither
rounding from unrounded edges nor the skip. 66 scenarios: none more than 0.1 %
above, 65 improved, no allocation added.

| Scenario                   |      Before |       After |  Change |
| -------------------------- | ----------: | ----------: | ------: |
| `nested-10000 leaf-style`  |   4,289,352 |     928,879 | -78.3 % |
| `nested-2000 leaf-style`   |     853,328 |     186,954 | -78.1 % |
| `text-10000 leaf-style`    |   3,898,113 |   1,457,601 | -62.6 % |
| `text-200 leaf-style`      |     217,173 |     175,412 | -19.2 % |
| `list-10000 grow-whole`    |   5,767,178 |   2,777,833 | -51.8 % |
| `list-10000 grow-fraction` |   5,990,343 |   3,997,632 | -33.3 % |
| `nested-10000 leaf-size`   |  17,142,350 |  13,786,604 | -19.6 % |
| `nested-10000 clone-leaf`  |  17,393,111 |  15,884,876 |  -8.7 % |
| `flat-10000 full`          |  31,690,397 |  30,550,581 |  -3.6 % |
| `text-10000 full`          | 230,734,459 | 230,723,536 |   0.0 % |
| `nested-10000 no-change`   |         857 |         767 | -10.5 % |

A clone of a tree of 2001 nodes, measured apart:

| Change                                     |  Before |   After |
| ------------------------------------------ | ------: | ------: |
| Nothing                                    |     783 |     687 |
| One leaf, path to it cloned                | 137,411 | 132,656 |
| The same leaf on the tree itself, no clone | 847,687 | 112,145 |

`std::round` became an addition and `std::trunc`, which gives the same bits
(200 million random doubles and the edge cases, no difference) and keeps the
registers of the pass.
