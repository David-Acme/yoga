# 0003. Errata policy

Status: Accepted, 2026-12-21 (auditor).
[0016](0016-classic-exceptions.md) names what `Classic` does not undo.

## Context

Fixing a layout bug can change what an existing application shows. Yoga has
errata bits that keep old behaviour available. Upstream turns ten of them on by
default, to keep old geometry ([registry](../reference/errata.md)). nacar runs
the default configuration
([triage](../spikes/2026-12-17-upstream-triage.md#how-to-read-this-file)).

## Decision

- A fix that changes the layout of a fresh tree is a **spec fix**. It applies by
  default and with `YGErrataNone`. A new bit restores the old behaviour. The bit
  is part of `Classic` and `All` only. It is never added to the default set.
- A fix that changes only the result after edits (a **history fix**), or turns a
  NaN or infinity into a number, gets no bit.

## Consequences

- A fork fix reaches nacar without any configuration.
- An application that needs the old result uses `Classic`, or sets the bit.
- A spec fix can change the determinism hash. Each such change is named.

## Options considered

- **Fixes off by default, behind a new default erratum**, as upstream keeps old
  geometry. Lost: nacar runs the default configuration and sets no errata, so a
  fix would never reach it. The default result has to be the correct one. Reopen
  if the fork must be a drop-in replacement for an application that cannot set
  `Classic`.
- **A bit for history fixes too.** Lost: the old result depends on the order of
  earlier edits, so no application can rely on it, and each bit adds a test on a
  hot path. Reopen if an application shows that it depends on one such result.

## Confirmation

- `tests/YGConfigTest.cpp` pins the default errata set.
- Each bit has a test of both sides
  ([guide](../guides/add-an-errata-bit.md#5-test-both-sides)). No merged change of
  the fork has added a bit yet.

## Sources

- `5d9aa7db`: "History-independence fix: no errata bit."
- `NACAR.md`, goal 5: upstream errata flags keep old behaviour available.
