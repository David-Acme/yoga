# 0006. Instruction counts are the performance gate, at 0.1%

Status: Accepted, 2026-12-17 (merge `82b9f9be`).
[0013](0013-measure-cycles-over-several-links.md) says when cycles overrule it, and
[0019](0019-a-fix-may-cost.md) when a fix may cost more.

## Context

Performance is a goal of the fork, and a gate must give the same answer twice.
Cachegrind counted the same instructions, allocations and layout hash in three
runs of every scenario (`2c7abf67`). The first CI bench job ran no test and
still passed (`8c041fb0`).

## Decision

- A pull request is compared with its base commit, built with the same flags, on
  the 45 [scenarios](../reference/benchmark.md#scenarios).
- A scenario fails if its instructions rise by more than 0.1%, or if an
  allocation count rises at all. Improvements never fail.
- The head runs twice and must give identical counts.

## Consequences

- Costs that instructions do not show pass the gate: cache misses, cycles and
  binary size. They are checked by hand
  ([guide](../guides/measure-a-performance-change.md#3-look-for-hidden-costs)).
- A change that trades one row against others fails if that row rises above the
  margin, even when the sum falls
  ([experiments](../spikes/experiments.md#style-value-memo)).

## Options considered

- **Wall-clock or cycle time.** Why it was not chosen is not recorded for the
  fork. Reopen: not recorded.
- **A committed baseline of absolute counts.** The gate compares with the built
  base instead. Why is not recorded. Reopen: not recorded.
- **Another margin.** Why 0.1% is not recorded. Reopen: not recorded.

## Confirmation

CI's `bench` job.

## Confidence

Low for the value of the margin, which has no recorded reason.

## Sources

- `2c7abf67`, `5e2e9fb1`, `7f241f39`, `8c041fb0`, merge `82b9f9be`.
- `NACAR.md`: performance changes report before and after counts.
