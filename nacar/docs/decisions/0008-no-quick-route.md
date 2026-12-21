# 0008. The recommended solution, never the quick route

Status: Accepted, 2026-12-16 (owner, as
[nacar ADR 0031](https://github.com/David-Acme/nacar/blob/wave3/docs/decisions/0031-recommended-solution-not-the-quick-route.md)).

## Context

The fork is nacar's layout engine and follows its rule. nacar's record gives the
cases that led to it. In the fork, a failing test must come before a fix
(`NACAR.md`).

## Decision

Every change implements the complete and correct solution. A fast path is
allowed only when it gives the same result as the full computation for every
input. A check, a tolerance or a baseline is never loosened to make something
pass. The exact definition is in nacar's record.

## Consequences

- A change takes longer and comes back less.
- Work that does not fit is split and written down in
  [plans](../plans/2026-12-21-roadmap.md). Nothing stands in for the missing part.

## Options considered

nacar's record rejects a debt marker in the code, and deciding case by case. See
it for the reasons. Reopen: by the owner, with a new record.

## Confirmation

Review by the auditor. The [ratchets](0005-oracle-ratchets.md) and the
[bench gate](0006-instruction-counts-as-the-performance-gate.md) stop two kinds
of shortcut. No check covers the rule as a whole.

## Sources

- nacar ADR 0031.
- `NACAR.md`, "Rules for changes".
