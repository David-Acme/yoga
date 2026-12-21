# 0003. Errata policy

Status: Proposed, 2026-12-21. The history half is in a merged commit. The rest
waits for the owner or the auditor.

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
  geometry. Why it lost is not recorded. Condition to reopen: not recorded.
- **A bit for history fixes too.** Why it lost is not recorded. Condition to
  reopen: not recorded.

## Confirmation

- `tests/YGConfigTest.cpp` pins the default errata set.
- Each bit has a test of both sides
  ([guide](../guides/add-an-errata-bit.md#5-test-both-sides)). No merged change of
  the fork has added a bit yet.

## Confidence

Low for the spec-fix half: it is not yet stated in any merged commit.

## Sources

- `5d9aa7db`: "History-independence fix: no errata bit."
- `NACAR.md`, goal 5: upstream errata flags keep old behaviour available.
