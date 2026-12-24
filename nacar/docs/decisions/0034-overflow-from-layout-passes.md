# 0034. The overflow flag belongs to the layout a node holds

Status: Accepted, 2026-12-22 (auditor).

## Context

`YGNodeLayoutGetHadOverflow` was written by whichever pass visited a node last.
A measure pass cleared and set it, a layout answered from the cache restored the
sizes and not the flag, and three early returns left it alone. A container also
read its child's flag right after the request that flexed it, which is often only
a measure.

So a relaid tree reported other flags than a new one, and a new tree could say
that a container does not overflow while an item of it does. An embedder uses
the flag to decide whether to clip or to lay out again.

## Options considered

Figures of a fuzzer of 400,000 random trees without errata, on `df5dd44e`. A
_silent container_ reports `false` while an item of it reports `true`, on a new
tree.

| Design                                                   | Live differs from new | Silent containers | New trees whose flags change |
| -------------------------------------------------------- | --------------------: | ----------------: | ---------------------------: |
| Before                                                   |                13,535 |            21,176 |                            - |
| A: layout passes write it, containers collect afterwards |                     0 |                 0 |                       22,608 |
| B: a bit in each cache entry, cleared before any return  |                     0 |            26,231 |                        7,797 |
| C: a bit in each cache entry, cleared where it was       |                11,058 |            21,199 |                           56 |

- **B.** A hit restores the flag its entry was stored with. Lost: a new tree
  keeps reading the flags of measure passes, so a live tree agrees with it on a
  wrong answer, more often than before. Reopen: no.
- **C.** Lost: the early returns leave the flag of an earlier pass, which depends
  on the requests a tree has seen. Reopen: no.
- **An erratum for the old flags.** Lost: the old answer of a new tree depends on
  which internal pass ran last, so no application can rely on it, and
  [decision 0003](0003-errata-policy.md) gives no bit to such a fix. Keeping it
  would also keep the writes of measure passes.

## Decision

Only layout passes write the flag, and a container collects its items' flags
after their last layout. [Overflow](../reference/had-overflow.md) has the rule.

`Classic` does not undo this change, as with the changes that
[decision 0016](0016-classic-exceptions.md) lists. No box moves.

## Consequences

- A container always reports the overflow of its items, grid lanes included. Some
  trees that said `false` now say `true`, and a few that said `true` for the
  flags of a measure pass now say `false`: of 40,000 new trees, 3,056 nodes
  changed to `true` and 64 to `false`.
- A measured node's answer no longer depends on `FixFlexBasisFitContent`.
- A hit of the cache does nothing more, and no field or cache bit is added.

## Confirmation

- `tests/YGHadOverflowTest.cpp`.
- The history oracle counts `overflow_steps`, `overflow_seeds` and
  `silent_steps` in its flex, grid and extended passes.

## Sources

- [Overflow](../reference/had-overflow.md), with the seeds that still differ.
- [Clean children study](../spikes/2026-12-22-clean-children.md#checks), which
  found one of these cases.
