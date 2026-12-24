# Studies and experiments

Dated records. Their figures are those of their date and are never updated. Each
starts with what still holds and what has been overtaken. Current facts are in
[reference](../reference).

| Date       | Study                                                                | Question                                                                   |
| ---------- | -------------------------------------------------------------------- | -------------------------------------------------------------------------- |
| 2026-12-17 | [Upstream triage](2026-12-17-upstream-triage.md)                     | Which open upstream issues and pull requests matter?                       |
| 2026-12-17 | [Oracle findings](2026-12-17-oracle-findings.md)                     | How history-dependent are the fork's base and v3.2.2?                      |
| 2026-12-17 | [Oracle root causes](2026-12-17-oracle-root-causes.md)               | What causes the history dependence?                                        |
| 2026-12-17 | [Memory baseline](2026-12-17-memory-baseline.md)                     | What does a tree cost in bytes and allocations?                            |
| 2026-12-17 | [Performance plan](2026-12-17-perf-plan.md)                          | Where do the instructions go?                                              |
| 2026-12-21 | [Experiments](experiments.md)                                        | What was tried and rejected, and when to try again?                        |
| 2026-12-21 | [Depth axis](2026-12-21-depth-axis.md)                               | What should a 2D layout engine offer for 3D content?                       |
| 2026-12-21 | [Style memo](2026-12-21-style-memo.md)                               | Where should values derived from the style be kept?                        |
| 2026-12-21 | [Fewer visits](2026-12-21-fewer-visits.md)                           | Why is a node visited so often, and what do other engines do?              |
| 2026-12-21 | [`max-content` hot path](2026-12-21-max-content-hot-path.md)         | Can layouts without the new features keep their cost?                      |
| 2026-12-21 | [Debug STL allocations](2026-12-21-debug-stl-allocations.md)         | Why does a layout allocate under MSVC Debug, and how is it walked without? |
| 2026-12-21 | [Pixel snapping](2026-12-21-pixel-snapping.md)                       | What else would bring Yoga closer to Chromium, at what cost?               |
| 2026-12-21 | [Cached edges](2026-12-21-cached-edge-designs.md)                    | Which write rule keeps margins and paddings independent of history?        |
| 2026-12-21 | [Subtree after padding](2026-12-21-subtree-after-padding.md)         | Which histories still differ after the edge fix?                           |
| 2026-12-22 | [Round only what changed](2026-12-22-round-only-what-changed.md)     | How can rounding skip what did not change and give the same bits?          |
| 2026-12-21 | [Auto-margin cost](2026-12-21-auto-margin-cost.md)                   | How can layouts without auto margins not pay for the fix?                  |
| 2026-12-22 | [Grid item definiteness](2026-12-22-grid-item-definiteness.md)       | Is a grid item an item of a column, and what else reads the direction?     |
| 2026-12-22 | [Clean children](2026-12-22-clean-children.md)                       | Can a container lay out only the children that changed?                    |
| 2026-12-22 | [A stored flex basis](2026-12-22-flex-basis-across-layouts.md)       | Can a basis kept from an earlier layout be repaired on use?                |
| 2026-12-22 | [Remaining oracle seeds](2026-12-22-remaining-seeds.md)              | What makes each seed that still fails do so, and which branch fixes it?    |
| 2026-12-21 | [Cache comparison variants](2026-12-21-cache-comparison-variants.md) | What does an erratum in the cache comparison cost?                         |
| 2026-12-21 | [Cache residue tolerance](2026-12-21-cache-residue-tolerance.md)     | Can the cache compare the computed size exactly?                           |
| 2026-12-22 | [Cost of two cache checks](2026-12-22-cache-check-cost.md)           | Can the new cache checks cost nothing in trees that do not need them?      |
| 2026-12-22 | [Against upstream](2026-12-22-against-upstream.md)                   | What do all the changes since the fork add up to?                          |
| 2026-12-22 | [Min-content percentages](2026-12-22-min-content-percentages.md)     | Why do the auto-margin trees differ, and what does a percentage count?     |
| 2026-12-22 | [Depth limits and history](2026-12-22-depth-limits-history.md)       | Do depth limits add differences between a live and a new tree?             |
| 2026-12-22 | [Automatic minimum trees](2026-12-22-automatic-minimum-trees.md)     | Why do trees with the automatic minimum miss Chrome?                       |
| 2026-12-23 | [Upstream report](2026-12-23-upstream-report.md)                     | What does one command measure between upstream and the fork?               |
| 2026-12-23 | [Growth with size](2026-12-23-growth-with-size.md)                   | Which costs grow with the number of items in one container?                |
| 2026-12-23 | [Against Taffy](2026-12-23-against-taffy.md)                         | Where is Taffy better than the fork, and is the comparison fair?           |

Tool results that are dated too, kept next to their tools:
[browser parity](../../browser-parity/README.md) and the figures in
[determinism](../../determinism/README.md).
