# Glossary

The terms the fork's documents use.

## History and the oracle

- **History**: the edits and layouts a tree went through before the current call.
- **History independence**: the result depends only on the current tree and the
  sizes passed in.
- **Live tree**: the tree that receives the edits and is laid out again.
- **Fresh tree**: a new tree built from the live tree's final state, laid out
  once.
- **Oracle**: the test that compares a live tree with a fresh tree, bit for bit.
- **Seed**: the number that generates one random scenario. The same seed gives
  the same scenario.
- **Scenario** (oracle): a sequence of steps. **Step**: one edit, followed by a
  layout check.
- **Pass** (oracle): a family of scenarios. There are the flex, grid and extended
  passes.
- **Mismatch**: a layout field whose bits differ between live and fresh.
- **Non-finite**: a layout field that is NaN or infinite.
- **Dirty step**: a step after which a node of the live tree is still dirty.
- **Visible**: a difference that moves a rounded pixel edge.
- **Fingerprint**: one hash over every value the oracle compared.
- **P→B** (pass to broken): a seed that passes on the base and fails on the head.
  The runner's per-seed output lets you count them.
- **Cluster**: failing seeds with the same first field and operation.
- **Shrink**: remove steps and settings while the seed still fails.
- **Clone session**: the extended pass's copy of the tree with shared children,
  copied on write.
- **Baseline**: the recorded counts a gate compares with.
- **Exact ratchet**: the counts must equal the baseline. **Ceiling ratchet**: the
  counts must not rise.

## Layout

- **Owner**: the parent node. **Owner size**: the width and height a node's
  percentages resolve against.
- **Available size**: the space offered to a node in a call.
- **Sizing mode**: how to use the available size: `StretchFit` (exactly),
  `FitContent` (at most) or `MaxContent` (no bound).
- **Measure function**: the callback that sizes a leaf, such as text.
- **Generation**: the number of one root layout. It tags values computed during
  that layout.
- **Dirty**: marked as changed, so the next layout must compute it.
- **Layout cache** and **measurement cache**: see
  [measurement cache](reference/measurement-cache.md).
- **Inexact cache hit**: a reused result whose key was not bit-equal.
- **Flex basis**: the size of a flex item before growing or shrinking.
- **Point scale factor**: pixels per point. **Pixel grid**: the positions that
  are whole pixels.

## Errata

- **Erratum**, **errata bit**: a configuration flag that keeps an old behaviour.
- **Default errata**: the bits a new configuration has on.
- **Classic**, **All**, **None**: the [presets](reference/errata.md#presets).
- **Spec fix**: changes the layout of a fresh tree. **History fix**: changes only
  the result after edits.

## Checks and tools

- **Determinism corpus**: the fixed set of trees whose layouts are hashed.
  **Determinism tree**: one of them. **Total hash**: the hash over all.
- **Scenario** (benchmark): one tree shape, size and operation.
- **Region**: the part of a benchmark process whose instructions are counted.
- **Capture**: a recorded real tree that upstream's benchmark replays.
- **Gate**: a check that must pass before a change merges.
- **Gentest**: upstream's generator of tests from a browser's layout.
- **Browser parity**: the check of those expectations against Chromium.

## People

- **Owner** (of the project): decides what the fork does.
- **Auditor**: reviews, reruns the checks, merges and pushes.
