# 0005. Exact and ceiling ratchets for the oracle

Status: Accepted, 2026-12-21 (merges `d217d7e1`, `5dceaa77`, `6438ceb1`).

## Context

The oracle still finds differences ([0002](0002-history-independence-and-the-oracle.md)).
A test that demands zero cannot pass, and a test that does not run protects
nothing: the grid pass once asserted zero outside the gate, so CI never ran it
and its counts were never pinned (`e179a1c7`).

## Decision

- **Exact ratchet** for the flex and grid passes. Their counts and fingerprint
  must equal the baseline file. A difference in either direction fails.
- **Ceiling ratchet** for the extended pass. No class may rise above its
  baseline. A fall passes. The fingerprint is recorded and not gated, because any
  fix changes it.
- A fix lowers the baseline in the same commit. A baseline is never raised to
  make the gate pass. One rose when its check became stricter, and the commit
  says so (`d766e37a`).

The baseline files are in `nacar/oracle/`.

## Consequences

- Every change that moves a count shows it in the diff.
- A baseline holds known failures. It is not a statement that they are
  acceptable.

## Options considered

- **Assert zero failures.** Lost: see Context. Reopen: when a pass counts zero.
- **A ceiling for the flex and grid passes too.** Why they are exact is not
  recorded beyond "a fix updates the baseline in the same commit" (`2ec6934d`).
  Reopen: not recorded.
- **An exact ratchet for the extended pass.** Why it is a ceiling is not
  recorded. Reopen: not recorded.

## Confirmation

`HistoryOracle.FlexPass`, `GridPass` and `ExtendedPass` in `ctest -L oracle`.

## Sources

- `2ec6934d`, `e179a1c7`, `d10701b6`, `d766e37a`.
- [Oracle README](../../oracle/README.md#the-ratchets).
