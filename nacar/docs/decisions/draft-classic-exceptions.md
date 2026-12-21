# Changes that Classic does not undo

Status: Proposed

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
with the base: 16 trees change. All have the `GridLanes` feature. Built alone,
react/yoga#2136 changes those 16, and react/yoga#2228 changes one of them, tree
424, only in nodes under a `max-content` keyword.
