# 0013. Measure cycles over several function orders

Status: Accepted, 2026-12-21 (auditor). It complements
[0006](0006-instruction-counts-as-the-performance-gate.md), which stays the
gate. [0019](0019-a-fix-may-cost.md) adds the case of a fix for a wrong result.

## Context

Cycles are the real goal of performance work, and the gate counts instructions.
One linked binary misleads: the same code varies by up to 5% with where the
linker puts each function. On 2026-12-21 a change that looked like 5% more
cycles on nested trees was 0.4% to 1.4% over 8 random function orders, within
the noise. A published figure taken from one link was wrong the same way
([figures](../spikes/2026-12-21-style-memo.md#cycles-on-hardware)).

## Decision

- A cycle figure comes from `run_scenarios.py cycles`: each side linked in
  several random function orders, run in turn, reported as the change of the
  mean with two standard errors ([tool](../reference/benchmark.md#cycles-on-hardware)).
- A change within two standard errors is reported as noise.
- The counters are user mode only, so that a busy kernel does not count.
- It is not a gate. It is run by hand, on an idle Linux machine.
- When the two disagree, cycles decide. A row above the instruction gate is
  accepted only if its cycles, over at least 30 function orders, do not rise by
  more than two standard errors, and the change lowers the cycles of another
  scenario by more than that. The merge and the study give both figures.

## Consequences

- It needs Linux, hardware counters and lld.
- A comparison takes about a minute.
- The rows share their programs, so they move together. Several rows with one
  sign are not extra evidence.
- With 28 rows, a row of unchanged code crosses two standard errors now and
  then, so `--self-check` can fail by chance. In the controls of 2026-12-21 the
  rows that did were branch or L1D misses, never cycles.
- A change under about 1% does not show with 8 orders. Confirm a small change
  with more links: the interval shrinks with their square root.
- A control with the same library on both sides, run with a prototype on an
  idle machine, gave all seven rows between +0.1% and +0.8%, each within two
  standard errors of 1.1% to 3.0%. A test with 12 identical copies of one
  program found no effect of the file (16 rounds, two scenarios, loaded machine,
  so an effect under about 0.5% would not be seen). The tool runs every
  measurement from a new copy at one path all the same, which costs nothing.

## Options considered

- **One link.** Lost: see Context. Reopen: not expected.
- **A gate on cycles.** Lost: CI's shared virtual machines give no stable
  counters. Reopen: a dedicated runner with counters.
- **Simulated cycles (cachegrind's cache simulation).** Lost as the measure of
  cycles: it models no pipeline, prefetch or branch predictor, and it depends on
  one layout too. Still used to explain a change. Reopen: not expected.
- **Aligning every function to 64 bytes.** Lost: it changes what is measured and
  does not remove the effect of the order. Reopen: not recorded.
- **Instructions decide alone.** Lost: on 2026-12-21, forcing one function
  inline saved 0.13% of the instructions of a nested tree and cost 1.8% of its
  cycles. Reopen: not expected.
- **Stopping other processes during the run.** Left out of the repository: it
  depends on the machine. Whoever measures may do it around the command.

## Confirmation

`cycles --self-check` compares a build with itself and fails on a significant
change. `ctest -L bench` tests the arithmetic and the refusals.

## Confidence

Medium for the 0.05% below which a change is not called significant: it was
chosen to sit under the gate's 0.1% and above the jitter of instruction counts.

## Sources

- Mytkowicz et al., "Producing wrong data without doing anything obviously
  wrong!", ASPLOS 2009, on link order as a source of measurement bias:
  <https://doi.org/10.1145/1508244.1508275>
- [lld: `--shuffle-sections`](https://man.archlinux.org/man/ld.lld.1)
- Branch `tooling`.
