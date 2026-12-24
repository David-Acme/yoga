# Decision records

One record per decision, numbered in the order it was written. Each says why.
How things work today is in [reference](../reference).

## Rules

- A record has Context, Decision, Consequences, Options considered,
  Confirmation and Sources. It adds Confidence only when confidence is low.
- A branch may name its record `draft-<subject>.md`. The auditor gives it the
  next number at the merge. Every file in this folder is in the index.
- Only the owner or the auditor accepts a record. `Proposed` means no source
  shows that one of them accepted it.
- An accepted record is not edited. A new record supersedes it, and both link to
  each other.
- Where no reason is on record, the record says "not recorded".

The format is [decision 0009](0009-documentation-standard.md).

## Index

| Number                                                     | Title                                                              | Status               | Source                                                                        |
| ---------------------------------------------------------- | ------------------------------------------------------------------ | -------------------- | ----------------------------------------------------------------------------- |
| [0001](0001-track-upstream-and-branch-roles.md)            | Track upstream `main`, and what each branch is for                 | Accepted, 2026-12-17 | `NACAR.md` (`fbcd93eb`)                                                       |
| [0002](0002-history-independence-and-the-oracle.md)        | Layout does not depend on history, and the oracle proves it        | Accepted, 2026-12-17 | `NACAR.md` goal 1; merge `d217d7e1`                                           |
| [0003](0003-errata-policy.md)                              | Errata policy                                                      | Accepted, 2026-12-21 | half shown by `5d9aa7db`                                                      |
| [0004](0004-determinism-and-floating-point.md)             | The same bits everywhere, with contraction off                     | Accepted, 2026-12-17 | `NACAR.md` goal 2; merge `2b4aea3f`                                           |
| [0005](0005-oracle-ratchets.md)                            | Exact and ceiling ratchets for the oracle                          | Accepted, 2026-12-21 | merges `d217d7e1`, `5dceaa77`, `6438ceb1`                                     |
| [0006](0006-instruction-counts-as-the-performance-gate.md) | Instruction counts are the performance gate, at 0.1%               | Accepted, 2026-12-17 | merge `82b9f9be`                                                              |
| [0007](0007-no-allocations-per-layout.md)                  | No allocation in a layout                                          | Accepted, 2026-12-17 | performance plan; merge `1d467184`                                            |
| [0008](0008-no-quick-route.md)                             | The recommended solution, never the quick route                    | Accepted, 2026-12-16 | nacar ADR 0031 (owner)                                                        |
| [0009](0009-documentation-standard.md)                     | Documentation standard                                             | Accepted, 2026-12-21 | owner request                                                                 |
| [0010](0010-processed-dimensions-in-style.md)              | Keep processed dimensions in `Style`                               | Accepted, 2026-12-21 | [study](../spikes/2026-12-21-style-memo.md); merge of style-memo              |
| [0011](0011-rare-node-data.md)                             | Keep rarely used node data in a block of its own                   | Accepted, 2026-12-21 | [plan](../plans/2026-12-21-depth-axis.md), part 0; merge of depth-axis        |
| [0012](0012-library-sets-fp-contract.md)                   | The library's build turns contraction off                          | Accepted, 2026-12-21 | merge of tooling; replaces a consequence of 0004                              |
| [0013](0013-measure-cycles-over-several-links.md)          | Measure cycles over several function orders                        | Accepted, 2026-12-21 | merge of tooling; complements 0006                                            |
| [0014](0014-child-walks-without-containers.md)             | A child walk builds no container                                   | Accepted, 2026-12-22 | merge of memory                                                               |
| [0015](0015-depth-after-the-2d-layout.md)                  | Lay out depth after the 2D layout, and leave the 2D tree alone     | Accepted, 2026-12-21 | [plan](../plans/2026-12-21-depth-axis.md), parts 1 and 2; branch `depth-axis` |
| [0016](0016-classic-exceptions.md)                         | Changes that Classic does not undo                                 | Accepted, 2026-12-21 | merge of react/yoga#2136 and #2228                                            |
| [0017](0017-max-content-processed-override.md)             | Layout overrides a processed dimension for `max-content`           | Accepted, 2026-12-21 | merge of react/yoga#2228 with decision 0010                                   |
| [0018](0018-swap-child-and-the-cache.md)                   | A swap keeps the cache only for a clean copy of the replaced child | Accepted, 2026-12-22 | merge of swap-child                                                           |
| [0019](0019-a-fix-may-cost.md)                             | A fix for a wrong result may cost instructions                     | Accepted, 2026-12-22 | merge of swap-child; complements 0006 and 0013                                |
| [0020](0020-edges-on-cached-layouts.md)                    | Edges on cached layouts                                            | Accepted, 2026-12-22 | merge of web-flex-basis                                                       |
| [0021](0021-grid-absolute-static-position.md)              | The static position of a grid's absolute child                     | Accepted, 2026-12-22 | absolute-static-offset, [widened](0052-grid-areas-of-absolute-children.md)    |
| [0022](0022-cache-exact-sizes.md)                          | Reuse a leaf result only for the sizes it was computed for         | Accepted, 2026-12-22 | merge of cache-gaps                                                           |
| [0023](0023-order-on-grid-items.md)                        | Grid places its items by `order`                                   | Accepted, 2026-12-22 | merge of grid-order                                                           |
| [0024](0024-pixel-rounding.md)                             | Pixel rounding from unrounded absolute edges                       | Accepted, 2026-12-22 | merge of rounding-final                                                       |
| [0025](0025-round-only-changed-subtrees.md)                | Round only the subtrees that changed                               | Accepted, 2026-12-22 | merge of rounding-final                                                       |
| [0026](0026-flex-basis-from-the-request.md)                | A flex basis comes from the request, never from an earlier pass    | Accepted, 2026-12-22 | merge of basis-from-request                                                   |
| [0027](0027-auto-margin-item-direction.md)                 | Auto margins follow the item's direction                           | Accepted, 2026-12-22 | merge of automargin-dir                                                       |
| [0028](0028-minimum-wins-over-maximum.md)                  | A minimum above the maximum is the size                            | Accepted, 2026-12-22 | merge of bounds                                                               |
| [0029](0029-item-limits-in-the-cache-key.md)               | A container's entry depends on the owner its item limits read      | Accepted, 2026-12-22 | merge of percent-bounds-cache                                                 |
| [0030](0030-moved-sizes-answer-one-request.md)             | A measurement moved by a limit answers one request                 | Accepted, 2026-12-22 | merge of percent-bounds-cache                                                 |
| [0031](0031-containers-exact-sizes.md)                     | Match a container's available sizes exactly                        | Accepted, 2026-12-22 | merge of percent-bounds-cache                                                 |
| [0032](0032-shared-children-in-clones.md)                  | What a clone sees of a shared child                                | Accepted, 2026-12-22 | merge of clone-contents                                                       |
| [0033](0033-depth-record-byte.md)                          | The depth record of a node is an atomic byte of `Node`             | Accepted, 2026-12-22 | merge of shared-trees                                                         |
| [0034](0034-overflow-from-layout-passes.md)                | The overflow flag belongs to the layout a node holds               | Accepted, 2026-12-22 | merge of `had-overflow`                                                       |
| [0035](0035-oracle-strict-errata.md)                       | The oracle compares only layouts that must not depend on history   | Accepted, 2026-12-22 | merge of `oracle-coverage`                                                    |
| [0036](0036-config-changes.md)                             | A changed configuration shows wherever its nodes are               | Accepted, 2026-12-22 | merge of `config-changes`                                                     |
| [0037](0037-set-children.md)                               | A new child list keeps the cache when it lays out as the old one   | Accepted, 2026-12-22 | merge of `set-children`                                                       |
| [0038](0038-inline-shape.md)                               | Hot functions state what is inlined                                | Accepted, 2026-12-22 | merge of `inline-shape`                                                       |
| [0039](0039-web-defaults-flex-shorthand.md)                | `flex` gives a 0% basis under web defaults                         | Accepted, 2026-12-22 | merge of `nan-final`                                                          |
| [0040](0040-aspect-ratio-transfer-sizes.md)                | An aspect ratio keeps the margin, and no size past the float range | Accepted, 2026-12-22 | merge of `nan-final`                                                          |
| [0041](0041-min-content-percentages.md)                    | Percentages in a min-content width count as zero                   | Accepted, 2026-12-22 | merge of `min-content-owner-width`                                            |
| [0042](0042-inline-edges.md)                               | Layout edges and grid item limits state what is inlined            | Accepted, 2026-12-22 | merge of `inline-shape`                                                       |
| [0043](0043-depth-limits.md)                               | Depth limits come down before the 2D layout                        | Accepted, 2026-12-22 | merge of `depth-limits`                                                       |
| [0044](0044-set-children-linear.md)                        | A child list is set in linear time and names each node once        | Accepted, 2026-12-22 | merge of `set-children-linear`, replaces part of [0037](0037-set-children.md) |
| [0045](0045-measure-func-dirty.md)                         | A changed measure function dirties its node                        | Accepted, 2026-12-23 | merge of `measure-func-dirty`                                                 |
| [0046](0046-grid-placement-search.md)                      | Grid placement skips what a search cannot find                     | Accepted, 2026-12-23 | merge of `grid-placement`                                                     |
| [0047](0047-cost-per-child.md)                             | The cost of a child does not grow with its siblings                | Accepted, 2026-12-23 | merge of `growth`                                                             |
| [0048](0048-flex-line-limits.md)                           | A line with no clamped item skips the work of its limits           | Accepted, 2026-12-24 | merge of `flex-start-size`                                                    |
| [0049](0049-absolute-search.md)                            | A static node remembers that it holds no absolute box              | Accepted, 2026-12-24 | merge of `absolute-search`                                                    |
| [0050](0050-grid-areas-within-reach.md)                    | A grid search meets only the areas within its reach                | Accepted, 2026-12-24 | merge of `grid-growth`                                                        |
| [0051](0051-lanes-covered-items.md)                        | Lanes are sized without the items that change nothing              | Accepted, 2026-12-24 | merge of `grid-growth`                                                        |
| [0052](0052-grid-areas-of-absolute-children.md)            | The grid area of an absolute child                                 | Accepted, 2026-12-24 | merge of `native-fixtures`                                                    |
| [0053](0053-flex-start-end.md)                             | `start` and `end` in flex containers                               | Accepted, 2026-12-24 | merge of `alignment`                                                          |
