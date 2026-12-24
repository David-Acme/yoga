# 0002. Layout does not depend on history, and the oracle proves it

Status: Accepted, 2026-12-17 (`NACAR.md`; merge `d217d7e1`).

## Context

Yoga keeps results between calls to lay out less on the next one. A reused value
can differ from what a new computation gives. Then the same tree has two layouts,
depending on the edits that led to it.

## Decision

- Laying out after any sequence of changes gives the same bits as laying out a
  fresh copy of the final tree.
- No NaN or infinite value reaches a computed layout.
- The proof is an [oracle](../../oracle/README.md): seeded random edits, and at
  every layout a bit-for-bit comparison of the live tree with a fresh tree. It
  uses only the public C API.

## Consequences

- A cache or a kept value is correct only if the oracle cannot tell it apart.
- The goal is not met. The oracle still counts differences, held by
  [ratchets](0005-oracle-ratchets.md).
- A performance change that changes what is reused must keep the oracle's counts.

## Options considered

- **Compare with `==` on floats.** An earlier differential test did, and counted
  NaN against NaN as a difference
  ([triage](../spikes/2026-12-17-upstream-triage.md#method)). The oracle compares
  bit patterns. Reopen: not recorded.
- **Make cache keys or inputs coarser so that both trees agree.** Measured and
  rejected, see [experiments](../spikes/experiments.md#exact-input-snapping).
  Reopen: with an exact integer layout unit.
- **Compare only the last layout.** The runner keeps it as
  `--final-layout-only`. A reproduction that checked only the last step could
  pass while a middle step failed (`cbf87dbc`), so every layout is checked.
  Reopen: not recorded.

## Confirmation

`ctest -L oracle`, in CI's `oracle` job.

## Sources

- `NACAR.md`, goal 1.
- `6858b3b4` (the oracle), `cbf87dbc`, merge `d217d7e1`.
