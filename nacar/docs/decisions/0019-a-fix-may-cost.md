# 0019. A fix for a wrong result may cost instructions

Status: Accepted, 2026-12-22 (auditor). It complements
[0006](0006-instruction-counts-as-the-performance-gate.md) and
[0013](0013-measure-cycles-over-several-links.md), which stay the rule for every
other change.

## Context

The gate fails a change whose instructions rise by more than 0.1% in one
scenario. [Decision 0013](0013-measure-cycles-over-several-links.md) lets such a
change through only if its cycles do not rise and another scenario gains. A
change that makes the engine compute something it left out can meet neither: the
base is faster because its answer is wrong. The replaced children of
[`YGNodeSwapChild`](0018-swap-child-and-the-cache.md) are the first case.

## Decision

A row above the gate is also accepted when all of this holds:

- the change fixes a wrong result, shown by a test that fails on the base;
- the cost is traced to the functions that cause it, and what only comes from
  the compiler's choices, such as a function no longer inlined, is removed;
- the cheaper designs that were found were measured, and the record of the
  change says why each one lost;
- the merge gives the instructions of the worst row. If a layout that visits
  nodes rises above the gate, it gives cycles too, over at least 30 function
  orders.

Allocations still may not rise.

## Consequences

- The base moves up with each such fix. The next change is compared with the
  corrected engine.
- Correctness comes before speed, and speed is won back in its own changes, where
  the gate applies in full.
- CI's `bench` job still reports the row as failed. The merge says why it was
  accepted.

## Options considered

- **No exception.** Lost: the fork would keep a wrong layout because it is cheap.
  Reopen: not expected.
- **A wider margin for fixes.** Lost: any figure would be arbitrary, and a fix
  under it would escape the search for a cheaper design. Reopen: if most fixes
  end up here with the same small cost.
- **Pay for a fix with an unrelated speed-up in the same change.** Lost: it hides
  both figures and mixes two reviews. Reopen: not expected.

## Confirmation

Review: the changelog of the fix and its section in
[changes from upstream](../changes-from-upstream.md) state the cost.

## Sources

- Owner, 2026-12-21: take every improvement that brings something real, if it
  damages nothing else, or find the design where both hold.
- Decisions 0006 and 0013.
