# 0016. Changes that Classic does not undo

Status: Accepted, 2026-12-21 (auditor).

## Context

[Decision 0003](0003-errata-policy.md) gives a fix that changes fresh output an
erratum bit, so that `YGErrataClassic` keeps the old geometry. Two applied changes alter layouts
under Classic:

- react/yoga#2136 aligns grid lanes items in the stacking axis. Grid lanes is
  an experimental feature.
- react/yoga#2228 honours `max-content`. The API accepted the keyword before,
  and layout ignored it.

## Options considered

- An erratum bit for each. Lost: Classic promises the geometry of stable
  behaviour. Bits are a limited registry. Reopen if grid lanes becomes stable
  while users depend on the old alignment, or if users depend on a `max-content`
  size being ignored.
- Not applying the changes. Lost: both fix results that differ from browsers.
  Reopen if upstream reverts them.
- Applying them without a bit. Chosen.

## Decision

Classic keeps legacy geometry for stable features. Experimental features and
keywords the old code ignored are exempt.

## Consequences

Under Classic, trees that use grid lanes or `max-content` can lay out
differently from earlier releases. No other tree of the determinism corpus
changes.

## Confirmation

The determinism corpus with `YGErrataClassic` forced on every tree, compared
with the base: 16 trees change. All have the `GridLanes` feature. With
react/yoga#2136 reverted, the hash is the base's, so react/yoga#2228 changes no
tree of the corpus. The corpus sets `max-content` only as a lone minimum or
maximum, which changes nothing, so it does not cover the keyword.
